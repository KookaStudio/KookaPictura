#!/usr/bin/env python3
"""Read Actions cache pressure and retire closed PR merge-ref caches."""

import http.client
import json
import os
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


def pressure(usage, quota):
    used = usage.get("active_caches_size_in_bytes")
    count = usage.get("active_caches_count")
    limit = quota.get("max_cache_size_gb")
    lines = ["### Repository Actions cache"]
    lines.append(f"Entries: {count:,}" if type(count) is int else "Entries: unavailable")
    measured = type(limit) in (int, float) and limit > 0
    if measured:
        lines.append(f"Reported limit: {limit:g} GiB")
    else:
        limit = 10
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


def report():
    def read(endpoint):
        try:
            result = api("GET", "actions/cache/" + endpoint)
            return result if isinstance(result, dict) else {}
        except (OSError, ValueError, KeyError, http.client.HTTPException) as exc:
            print(f"Cache {endpoint} unavailable ({type(exc).__name__})")
            return {}

    text = pressure(read("usage"), read("storage-limit"))
    print(text)
    if os.getenv("GITHUB_STEP_SUMMARY"):
        try:
            with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as summary:
                summary.write(text)
        except OSError:
            print("Cache summary unavailable")


def page(request, index, **filters):
    query = urlencode(dict(per_page=PAGE, page=index, sort="created_at", direction="asc", **filters))
    return request("GET", "actions/caches?" + query)


def candidates(request, hour):
    # Rotate through the full list so old caches for active PRs cannot hide
    # closed ones. Bound discovery even on repositories with many small keys.
    first = page(request, 1)
    pages = (first.get("total_count", 0) + PAGE - 1) // PAGE
    if not pages:
        return
    seen = set()
    for offset in range(min(pages, 8)):
        index = (hour + offset) % pages + 1
        data = first if index == 1 else page(request, index)
        entries = data.get("actions_caches", [])
        start = (hour // pages * 17) % max(1, len(entries))
        for entry in entries[start:] + entries[:start]:
            match = MERGE_REF.fullmatch(entry.get("ref", ""))
            if match and match[1] not in seen:
                seen.add(match[1])
                yield match[1]
                if len(seen) == 20:
                    return


def cleanup(number, budget, request=api, pause=time.sleep):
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
        entries = page(request, index, ref=ref).get("actions_caches", [])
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


def maintain(number=None):
    # Each delete needs a fresh PR state read. The hourly sweep uses at most
    # 300 paired requests plus 9 discovery pages and up to 4 other reads
    # per candidate (20 PRs), leaving room in the 1,000-request hourly quota.
    remaining = 30 if number is not None else 150
    numbers = [number] if number is not None else candidates(api, int(time.time() // 3600))
    for candidate in numbers:
        removed = cleanup(candidate, remaining)
        print(f"PR #{candidate}: {removed} cache ID(s) processed")
        remaining -= removed
        if not remaining:
            print("Reached the run budget. Remaining entries are eligible for the hourly sweep.")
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


if __name__ == "__main__":
    if sys.argv[1:] == ["--self-check"]:
        check_pressure()
        check_cleanup()
    elif sys.argv[1:] == ["report"]:
        report()
    elif sys.argv[1:] == ["sweep"]:
        maintain()
    elif len(sys.argv) == 3 and sys.argv[1] == "cleanup":
        maintain(sys.argv[2])
    else:
        sys.exit("Expected report, cleanup PR_NUMBER, sweep or --self-check")
