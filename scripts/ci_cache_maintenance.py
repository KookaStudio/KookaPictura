#!/usr/bin/env python3
"""Read Actions cache pressure and retire closed PR merge-ref caches."""

import http.client
import json
import os
from pathlib import Path
import re
import sys
import time
from urllib.parse import urlencode

GIB = 1024**3
PAGE = 100
MERGE_REF = re.compile(r"refs/pull/([1-9][0-9]*)/merge")


def api(method, path):
    # Use one fixed host and never forward the job token across redirects.
    conn = http.client.HTTPSConnection("api.github.com", timeout=15)
    try:
        conn.request(method, f"/repos/{os.environ['GITHUB_REPOSITORY']}/{path}", headers={
            "Authorization": "Bearer " + os.environ["GH_TOKEN"],
            "Accept": "application/vnd.github+json",
            "User-Agent": "pictura-ci-cache",
        })
        response = conn.getresponse()
        data = response.read()
        if response.status == 404:
            return {}
        if response.status not in (200, 204):
            raise OSError(f"Actions cache API returned HTTP {response.status}")
        if method == "GET" and int(response.getheader("X-RateLimit-Remaining", "1000")) <= 250:
            if path.startswith(("actions/caches?", "pulls/")):
                raise OSError("Leaving the remaining API budget for CI")
        return json.loads(data) if data else {}
    finally:
        conn.close()


def capacity(usage, quota):
    used = usage.get("active_caches_size_in_bytes")
    limit = quota.get("max_cache_size_gb")
    measured = type(limit) in (int, float) and limit > 0
    return used, limit if measured else 10, measured


def under_pressure(usage, quota):
    used, limit, _ = capacity(usage, quota)
    return type(used) is int and used >= 0.9 * limit * GIB


def pressure(usage, quota):
    used, limit, measured = capacity(usage, quota)
    count = usage.get("active_caches_count")
    lines = ["### Repository Actions cache"]
    lines.append(f"Entries: {count:,}" if type(count) is int else "Entries: unavailable")
    if measured:
        lines.append(f"Reported limit: {limit:g} GiB")
    else:
        lines.append("Limit unavailable. The 10 GiB reference is not a measured quota.")
    if type(used) is int and used >= 0:
        fraction = used / GIB / limit
        basis = "reported limit" if measured else "reference"
        lines.append(f"Usage: {used / GIB:.2f} GiB ({fraction:.1%} of {basis})")
        if fraction >= 0.9:
            lines.append(f"Eviction pressure: near or above the {basis}.")
        else:
            lines.append(f"Eviction pressure: below 90% of the {basis}.")
    else:
        lines.append("Usage and eviction pressure unavailable.")
    return "\n\n".join(lines) + "\n"


def read_metrics(request):
    def read(endpoint):
        try:
            result = request("GET", "actions/cache/" + endpoint)
            return result if isinstance(result, dict) else {}
        except (OSError, ValueError, KeyError, http.client.HTTPException) as exc:
            print(f"Cache {endpoint} unavailable ({type(exc).__name__})")
            return {}

    return read("usage"), read("storage-limit")


def inventory(data):
    entries = data.get("actions_caches")
    total = data.get("total_count")
    if not isinstance(entries, list):
        return "Cache size breakdown unavailable.\n"
    if type(total) is int and len(entries) == total:
        scope = f"All {total:,} listed entries"
    else:
        count = f"{total:,}" if type(total) is int else "unknown"
        scope = f"Partial sample of the largest entries ({len(entries):,} of {count})"
    sizes = {}
    missing = 0
    for entry in entries:
        size = entry.get("size_in_bytes")
        if type(size) is not int or size < 0:
            missing += 1
            continue
        ref = entry.get("ref")
        if ref == "refs/heads/master":
            group = "master"
        elif isinstance(ref, str) and MERGE_REF.fullmatch(ref):
            group = "PR merge refs (open or closed)"
        else:
            group = "Other refs"
        family = "sccache" if str(entry.get("key", "")).startswith("sccache/") else "Other keys"
        sizes[group, family] = sizes.get((group, family), 0) + size
    lines = [scope, ""]
    if sizes:
        lines.extend(["| Scope | Family | MiB |", "|---|---|---:|"])
        for (group, family), size in sorted(sizes.items(), key=lambda item: -item[1]):
            lines.append(f"| {group} | {family} | {size / 1024**2:.2f} |")
    if missing:
        lines.append(f"\nEntries with unknown size omitted from breakdown: {missing}")
    return "\n".join(lines) + "\n"


def report():
    text = pressure(*read_metrics(api))
    try:
        text += "\n" + inventory(page(api, 1, largest=True))
    except (OSError, ValueError, KeyError, AttributeError, http.client.HTTPException):
        text += "\nCache size breakdown unavailable.\n"
    print(text)
    if os.getenv("GITHUB_STEP_SUMMARY"):
        try:
            with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as summary:
                summary.write(text)
        except OSError:
            print("Cache summary unavailable")


def page(request, index, largest=False, **filters):
    sort, direction = ("size_in_bytes", "desc") if largest else ("created_at", "asc")
    query = urlencode(dict(per_page=PAGE, page=index, sort=sort, direction=direction, **filters))
    return request("GET", "actions/caches?" + query)


def largest_candidates(request):
    # Keep at least half the candidate slots for rotating discovery.
    numbers = []
    for entry in page(request, 1, largest=True).get("actions_caches", []):
        match = MERGE_REF.fullmatch(entry.get("ref", ""))
        if match and match[1] not in numbers:
            numbers.append(match[1])
            if len(numbers) == 10:
                break
    return numbers


def discovery_slot(timestamp):
    return int(timestamp // 1800)


def candidates(request, slot, exclude=()):
    # Rotate through the full list so old caches for active PRs cannot hide
    # closed ones. Bound discovery even on repositories with many small keys.
    seen = set(exclude)
    first = page(request, 1)
    pages = (first.get("total_count", 0) + PAGE - 1) // PAGE
    if not pages:
        return
    for offset in range(min(pages, 8)):
        index = (slot + offset) % pages + 1
        data = first if index == 1 else page(request, index)
        entries = data.get("actions_caches", [])
        start = (slot // pages * 17) % max(1, len(entries))
        for entry in entries[start:] + entries[:start]:
            match = MERGE_REF.fullmatch(entry.get("ref", ""))
            if match and match[1] not in seen:
                seen.add(match[1])
                yield match[1]
                if len(seen) == 20:
                    return


def cleanup(number, budget, request=api, pause=time.sleep, largest=False):
    if not re.fullmatch(r"[1-9][0-9]*", number):
        raise ValueError("Expected a positive PR number")
    ref = f"refs/pull/{number}/merge"

    def closed():
        pr = request("GET", "pulls/" + number)
        return pr.get("number") == int(number) and pr.get("state") == "closed"

    if not closed():
        return 0
    # Collect IDs before deleting. Removing page one shifts later pages.
    ids = {}
    for index in range(1, (budget + PAGE - 1) // PAGE + 1):
        entries = page(request, index, largest=largest, ref=ref).get("actions_caches", [])
        for entry in entries:
            cache_id = entry.get("id")
            if entry.get("ref") == ref and type(cache_id) is int and cache_id > 0:
                ids[cache_id] = None
        if len(entries) < PAGE:
            break

    removed = 0
    for cache_id in ids:
        if removed >= budget or not closed():
            break
        request("DELETE", f"actions/caches/{cache_id}")
        removed += 1
        pause(1.1)
    return removed


def maintain(request=api, pause=time.sleep):
    # The sweep has 150 paired checks/deletes, two pressure reads, up to ten
    # discovery pages, and at most three initial reads per candidate (20 PRs).
    remaining = 150
    usage, quota = read_metrics(request)
    priority = under_pressure(usage, quota)
    if priority:
        print(pressure(usage, quota))
    large = largest_candidates(request) if priority else []
    numbers = large + list(candidates(request, discovery_slot(time.time()), large))
    for candidate in numbers:
        # Reserve 30 deletes for smaller entries outside the largest page.
        reserve = 30 if candidate in large and len(numbers) > len(large) else 0
        if remaining <= reserve:
            continue
        removed = cleanup(candidate, remaining - reserve, request, pause, largest=priority)
        print(f"PR #{candidate}: {removed} cache ID(s) processed")
        remaining -= removed
        if not remaining:
            print("Reached the run budget. Remaining entries are eligible for later sweeps.")
            break


def check_pressure():
    usage = {"active_caches_count": 1234, "active_caches_size_in_bytes": 11 * GIB}
    actual = pressure(usage, {"max_cache_size_gb": 20})
    assert "1,234" in actual and "55.0% of reported limit" in actual
    unknown = pressure(usage, {})
    assert "Limit unavailable" in unknown and "110.0% of reference" in unknown
    assert "near or above" in unknown
    assert "Usage and eviction pressure unavailable" in pressure({}, {})
    assert "0.00 GiB" in pressure({"active_caches_size_in_bytes": 0}, {})
    assert not under_pressure(usage, {"max_cache_size_gb": 20})
    assert under_pressure(usage, {}) and not under_pressure({}, {})
    sample = {"total_count": 1234, "actions_caches": [
        {"ref": "refs/heads/master", "key": "sccache/a", "size_in_bytes": GIB},
        {"ref": "refs/pull/12/merge", "size_in_bytes": GIB // 2},
        {"ref": "refs/pull/13/merge"},
    ]}
    text = inventory(sample)
    assert "Partial sample" in text and "3 of 1,234" in text
    assert "master | sccache | 1024.00" in text and "Other keys | 512.00" in text
    assert "unknown size" in text
    assert "All 3 listed" in inventory(dict(sample, total_count=3))
    assert "unavailable" in inventory({})


def check_schedule():
    path = Path(__file__).resolve().parents[1] / ".github/workflows/ci-cache-cleanup.yml"
    workflow = path.read_text()
    triggers = workflow.split("\non:\n", 1)[1].split("\npermissions:", 1)[0].strip()
    assert triggers == "schedule:\n    - cron: '7,37 * * * *'"
    assert "ref: refs/heads/master" in workflow
    assert "persist-credentials: false" in workflow
    assert "run: python3 -I scripts/ci_cache_maintenance.py sweep" in workflow
    assert [discovery_slot(minute * 60) for minute in (7, 37, 67)] == [0, 1, 2]


def check_cleanup():
    from urllib.parse import parse_qs

    deleted = []
    states = []
    reopen_after_delete = False
    entries = [
        {"id": 1, "ref": "refs/heads/master"},
        {"id": 2, "ref": "refs/pull/120/merge"},
        {"id": 3, "ref": "refs/pull/12/head"},
        {"id": 4, "ref": "refs/pull/12/merge/extra"},
    ] + [{"id": i, "ref": "refs/pull/12/merge"} for i in range(5, 1205)]

    def fake(method, path):
        if method == "DELETE":
            deleted.append(path)
            if reopen_after_delete:
                states.append("open")
            return {}
        if path == "pulls/12":
            return {"number": 12, "state": states.pop(0) if states else "closed"}
        query = parse_qs(path.split("?")[1])
        if "ref" in query:
            assert query["ref"] == ["refs/pull/12/merge"]
        end = int(query["page"][0]) * PAGE
        return {"total_count": len(entries), "actions_caches": entries[end - PAGE:end]}

    states.extend(["open", "closed", "open"])
    assert cleanup("12", 10, fake, lambda _: None) == 0
    assert cleanup("12", 10, fake, lambda _: None) == 0
    assert not deleted

    reopen_after_delete = True
    assert cleanup("12", 10, fake, lambda _: None) == 1
    assert deleted == ["actions/caches/5"]
    deleted.clear()
    reopen_after_delete = False

    assert cleanup("12", 125, fake, lambda _: None) == 125
    assert deleted == [f"actions/caches/{i}" for i in range(5, 130)]
    assert set(candidates(fake, 0)) == {"12", "120"}

    # A large open PR and master precede a large closed PR. A small closed
    # PR is visible only to the rotating pass. Avoid any live API or sleep.
    deleted.clear()
    rows = [
        {"id": 1, "ref": "refs/pull/1/merge", "size_in_bytes": 1},
        {"id": 2, "ref": "refs/heads/master", "size_in_bytes": 500},
        {"id": 3, "ref": "refs/pull/3/merge", "size_in_bytes": 400},
    ] + [{"id": i, "ref": "refs/pull/4/merge", "size_in_bytes": i} for i in range(4, 204)]
    reads = []

    def competing(method, path):
        if method == "DELETE":
            deleted.append(path)
            return {}
        reads.append(path)
        if path == "actions/cache/usage":
            return {"active_caches_size_in_bytes": 18 * GIB}
        if path == "actions/cache/storage-limit":
            return {"max_cache_size_gb": 20}
        if path.startswith("pulls/"):
            number = int(path.split("/")[1])
            return {"number": number, "state": "open" if number == 3 else "closed"}
        query = parse_qs(path.split("?")[1])
        selected = rows
        if "ref" in query:
            selected = [r for r in rows if r["ref"] == query["ref"][0]]
        if query["sort"] == ["size_in_bytes"]:
            assert query["direction"] == ["desc"]
            selected = sorted(selected, key=lambda row: -row["size_in_bytes"])
        end = int(query["page"][0]) * PAGE
        return {"total_count": len(selected), "actions_caches": selected[end - PAGE:end]}

    maintain(request=competing, pause=lambda _: None)
    assert deleted == [f"actions/caches/{i}" for i in range(203, 83, -1)] + ["actions/caches/1"]
    assert len(reads) <= 150 + 2 + 10 + 3 * 20
    assert reads.count("pulls/4") == 121


if __name__ == "__main__":
    if sys.argv[1:] == ["--self-check"]:
        check_schedule()
        check_pressure()
        check_cleanup()
    elif sys.argv[1:] == ["report"]:
        report()
    elif sys.argv[1:] == ["sweep"]:
        maintain()
    else:
        sys.exit("Expected report, sweep or --self-check")
