#!/usr/bin/env python3
"""Publish Qt build and sccache metrics from the shared executor."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from ci_build_cache import build_summary


def read_text(path):
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def author_permission(repository, login):
    return subprocess.run(
        ["gh", "api", "--method", "GET", f"repos/{repository}/collaborators/{login}/permission",
         "--jq", ".permission"],
        capture_output=True, text=True, timeout=15, check=True,
    ).stdout.strip()


def cache_policy(env, event, permission=author_permission):
    if env.get("GITHUB_EVENT_NAME") in ("push", "workflow_dispatch"):
        if env.get("GITHUB_REF") == "refs/heads/master":
            return "READ_WRITE", "master"
    if env.get("GITHUB_EVENT_NAME") != "pull_request":
        return "READ_ONLY", "outside master or a pull request"

    # The event's author_association can differ from the live PR. Ask for
    # current repository access, only after ruling out forks and automation.
    try:
        pr = event["pull_request"]
        repo_id = pr["head"]["repo"]["id"]
        if not repo_id or str(repo_id) != env["GITHUB_REPOSITORY_ID"]:
            return "READ_ONLY", "fork or unknown source"
        if pr["head"]["ref"] == "release-please--branches--master":
            return "READ_ONLY", "release pull request"
        user = pr["user"]
        login = user["login"]
        if user["type"] != "User" or not re.fullmatch(r"[a-zA-Z0-9_-]+", login):
            return "READ_ONLY", "automated or unknown author"
        actor = env["GITHUB_ACTOR"]
        if not actor or actor.lower().endswith("[bot]"):
            return "READ_ONLY", "automated or unknown actor"
        role = permission(env["GITHUB_REPOSITORY"], login)
    except (KeyError, TypeError):
        return "READ_ONLY", "incomplete pull request metadata"
    except (OSError, subprocess.SubprocessError) as error:
        return "READ_ONLY", f"permission lookup failed ({error})"
    if role in ("admin", "maintain", "write"):
        return "READ_WRITE", f"same-repository author with {role} access"
    return "READ_ONLY", "author lacks confirmed write access"


def publish_policy(env):
    try:
        event = json.loads(read_text(Path(env["GITHUB_EVENT_PATH"])))
    except ValueError:
        event = {}
    mode, reason = cache_policy(env, event)
    print(f"sccache: {mode} ({reason})")
    with Path(env["GITHUB_OUTPUT"]).open("a", encoding="utf-8") as output:
        output.write(f"mode={mode}\n")


def parse_stats(text, stderr=""):
    try:
        snapshot = json.loads(text)
        # 0.23 emits synthetic empty counters with a null mode when offline.
        # Older JSON has no mode field. Also honor explicit server warnings.
        if not isinstance(snapshot, dict) or "no server responded" in stderr.lower():
            return None
        if "effective_cache_mode" in snapshot and snapshot["effective_cache_mode"] is None:
            return None
        stats = snapshot["stats"]
        hits = stats["cache_hits"]["counts"]
        misses = stats["cache_misses"]["counts"]
        for counts in (hits, misses):
            if not isinstance(counts, dict) or any(
                type(n) is not int or n < 0 for n in counts.values()
            ):
                return None
    except (ValueError, KeyError, TypeError):
        return None

    # "adv_counts" breaks down the same requests by compiler. Adding it
    # to "counts" would double-count the language totals.
    result = {}
    for prefix, h, m in (
        ("", sum(hits.values()), sum(misses.values())),
        ("rust_", hits.get("Rust", 0), misses.get("Rust", 0)),
        ("cpp_", hits.get("C/C++", 0), misses.get("C/C++", 0)),
    ):
        result[prefix + "hits"] = h
        result[prefix + "misses"] = m
        result[prefix + "hit_rate_percent"] = round(100 * h / (h + m), 3) if h + m else None
    result["effective_mode"] = snapshot.get("effective_cache_mode")
    result["writes"] = stats.get("cache_writes")
    result["write_errors"] = stats.get("cache_write_errors")
    return result


def collect(directory, env):
    def number(name, convert=int):
        try:
            return convert(env.get(name, ""))
        except ValueError:
            return None

    log = read_text(directory / "qt-build.log")
    build = build_summary(log)
    stats = parse_stats(
        read_text(directory / "qt-sccache.json"),
        read_text(directory / "qt-sccache.json.stderr"),
    )
    metrics = {
        "run_id": env.get("GITHUB_RUN_ID"),
        "sha": env.get("GITHUB_SHA"),
        "ref": env.get("GITHUB_REF"),
        "job": env.get("GITHUB_JOB"),
        "change_classes": env.get("CHANGE_CLASSES") or "unavailable",
        "cache_state": env.get("CACHE_STATE") or "unavailable",
        "cache_matched_key": env.get("CACHE_MATCHED_KEY") or None,
        "cache_key": env.get("CACHE_KEY") or None,
        "restored_uncompressed_bytes": number("RESTORED_BYTES"),
        "saved_uncompressed_bytes": number("SAVED_BYTES"),
        "saved_archive_bytes": number("ARCHIVE_BYTES"),
        "restore_seconds": number("RESTORE_SECONDS", float),
        "validation_seconds": number("VALIDATION_SECONDS", float),
        "upload_seconds": number("UPLOAD_SECONDS", float),
        "cache_save_outcome": env.get("CACHE_SAVE_OUTCOME") or "skipped",
        "build_duration_seconds": build["duration_seconds"],
        "ninja_edges": build["ninja_edges"],
        "sccache_mode": env.get("SCCACHE_GHA_RW_MODE"),
    }
    for stage, seconds in re.findall(r"^timing: (\w+)=([0-9]+\.[0-9]+)s$", log, re.M):
        metrics[f"stage_{stage}_seconds"] = float(seconds)
    if env.get("QT_STARTED"):
        metrics["time_to_last_shard_seconds"] = None
        try:
            shards = json.loads(read_text(directory / "qt-shard-metrics.json"))
            if len(shards["shards"]) == 4:
                end = shards["finished_at"]
                metrics["time_to_last_shard_seconds"] = round(end - float(env["QT_STARTED"]), 3)
                metrics["stage_ctest_seconds"] = round(end - shards["started_at"], 3)
        except (ValueError, KeyError, TypeError):
            pass
    for name in ("hits", "misses", "hit_rate_percent", "rust_hits", "rust_misses",
                 "rust_hit_rate_percent", "cpp_hits", "cpp_misses", "cpp_hit_rate_percent",
                 "writes", "write_errors", "effective_mode"):
        metrics[f"sccache_{name}"] = stats[name] if stats is not None else None
    return metrics


def publish(directory, env):
    metrics = collect(directory, env)
    output = directory / "qt-build-cache-metrics.json"
    output.write_text(json.dumps(metrics, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    with Path(env["GITHUB_STEP_SUMMARY"]).open("a", encoding="utf-8") as handle:
        handle.write(f"### Qt build and cache measurements ({metrics['job']})\n\n")
        handle.write("| Metric | Value |\n|---|---|\n")
        for name, value in metrics.items():
            handle.write(f"| {name} | {value if value is not None else 'n/a'} |\n")


def check_stats():
    for text in ("", "broken", "null", '{"stats": {}}', '{"stats": {"cache_hits": []}}'):
        assert parse_stats(text) is None
    stats = {
        "cache_hits": {"counts": {"Rust": 3}, "adv_counts": {"Rust": 3}},
        "cache_misses": {"counts": {"C/C++": 2, "Rust": 1}},
        "cache_writes": 2, "cache_write_errors": 1,
    }
    assert parse_stats(json.dumps({"stats": stats})) == {
        "hits": 3, "misses": 3, "hit_rate_percent": 50,
        "rust_hits": 3, "rust_misses": 1, "cpp_hits": 0, "cpp_misses": 2,
        "rust_hit_rate_percent": 75, "cpp_hit_rate_percent": 0,
        "writes": 2, "write_errors": 1, "effective_mode": None,
    }
    stats["cache_hits"]["counts"] = {}
    stats["cache_misses"]["counts"] = {}
    assert parse_stats(json.dumps({"stats": stats, "effective_cache_mode": None})) is None
    assert parse_stats(json.dumps({"stats": stats}), "sccache: no server responded") is None
    idle = parse_stats(json.dumps({"stats": stats, "effective_cache_mode": "READ_WRITE"}))
    assert idle["effective_mode"] == "READ_WRITE"
    assert idle["rust_hit_rate_percent"] is None and idle["cpp_hit_rate_percent"] is None
    assert idle["hits"] == idle["misses"] == 0 and idle["hit_rate_percent"] is None
    stats["cache_hits"]["counts"] = {"Rust": -1}
    assert parse_stats(json.dumps({"stats": stats})) is None


def check_report():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        summary = root / "summary"
        env = {"GITHUB_STEP_SUMMARY": str(summary), "RESTORED_BYTES": "0"}
        (root / "qt-build.log").write_text(
            "== pictura build ==\n[1/1] link\ntiming: pictura_build=1.500s\n"
            "== qt build tail ==\nninja: no work to do.\ntiming: qt_build_tail=0.250s\n"
            "timing: ctest=8.000s\n", encoding="utf-8",
        )
        publish(root, env)
        metrics = json.loads(read_text(root / "qt-build-cache-metrics.json"))
        assert metrics["build_duration_seconds"] == 1.75 and metrics["ninja_edges"] == 1
        clock = {"QT_STARTED": "100"}
        assert collect(root, clock)["time_to_last_shard_seconds"] is None
        (root / "qt-shard-metrics.json").write_text(json.dumps({
            "shards": [{}, {}, {}, {}], "started_at": 125, "finished_at": 140.5,
        }))
        assert collect(root, clock)["time_to_last_shard_seconds"] == 40.5
        assert collect(root, clock)["stage_ctest_seconds"] == 15.5
        assert metrics["stage_ctest_seconds"] == 8
        assert metrics["restored_uncompressed_bytes"] == 0
        assert metrics["sccache_hits"] is None and "| sccache_hits | n/a |" in read_text(summary)


def check_policy():
    env = {"GITHUB_EVENT_NAME": "pull_request", "GITHUB_REPOSITORY_ID": "42",
           "GITHUB_REPOSITORY": "example/project", "GITHUB_ACTOR": "dev"}
    pr = {"head": {"repo": {"id": 42}, "ref": "feature"}, "user": {"type": "User", "login": "author"}}
    event = {"pull_request": pr}

    def unavailable(*_):
        raise subprocess.TimeoutExpired("gh", 15)

    def unexpected(*_):
        raise AssertionError("permission lookup should have been skipped")

    release = pr | {"head": pr["head"] | {"ref": "release-please--branches--master"}}
    assert cache_policy(env, {"pull_request": release}, unexpected)[0] == "READ_ONLY"
    for association in (None, "NONE", "MEMBER"):
        if association:
            pr["author_association"] = association
        for role in ("admin", "maintain", "write", "read", "triage", "none", ""):
            def lookup(repo, login):
                assert (repo, login) == ("example/project", "author")
                return role
            expected = "READ_WRITE" if role in ("admin", "maintain", "write") else "READ_ONLY"
            assert cache_policy(env, event, lookup)[0] == expected
        assert cache_policy(env, event, unavailable)[0] == "READ_ONLY"
    for patch in ({"head": {"repo": {"id": 43}}}, {"head": {"repo": None}},
                  {"user": {"type": "Bot", "login": "automation"}}, {"user": {}}):
        assert cache_policy(env, {"pull_request": pr | patch}, unexpected)[0] == "READ_ONLY"
    assert cache_policy(env | {"GITHUB_ACTOR": "app[bot]"}, event, unexpected)[0] == "READ_ONLY"
    for trigger in ("push", "workflow_dispatch"):
        base = {"GITHUB_EVENT_NAME": trigger, "GITHUB_REF": "refs/heads/master"}
        assert cache_policy(base, {}, unexpected)[0] == "READ_WRITE"
        assert cache_policy(base | {"GITHUB_REF": "refs/heads/topic"}, {}, unexpected)[0] == "READ_ONLY"


def check_workflow():
    root = Path(__file__).resolve().parents[1]
    workflow = (root / ".github/workflows/ci.yml").read_text(encoding="utf-8")
    assert "push:\n    branches: [master]" in workflow
    assert "cache_mode: ${{ steps.cache_policy.outputs.mode }}" in workflow
    assert "python3 scripts/ci_qt_metrics.py --cache-policy" in workflow
    assert "SCCACHE_GHA_RW_MODE" not in workflow.split("jobs:", 1)[0]
    for name in ("lint", "test-workspace", "test-renderer", "gpu-parity", "windows-render", "qt-build"):
        job = workflow.split(f"  {name}:\n", 1)[1].split("    steps:", 1)[0]
        assert "needs: changes" in job
        value = "&cache_mode ${{ needs.changes.outputs.cache_mode || 'READ_ONLY' }}" if name == "lint" else "*cache_mode"
        assert "SCCACHE_GHA_RW_MODE: " + value in job
    assert "SCCACHE_GHA_VERSION" not in workflow
    master = "${{ github.ref == 'refs/heads/master' }}"
    for block in workflow.split("uses: Swatinem/rust-cache@")[1:]:
        assert "save-if: " + master in block.split("\n\n", 1)[0]
    assert 'cache-targets: "false"\n          shared-key: linux-registry' in workflow
    job, rest = workflow.split("  qt-build:\n", 1)[1].split("  qt-ctest:\n", 1)
    gate = rest.split("  qt-headless:\n", 1)[1]
    assert "CXX: g++" in job and "-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON" in job
    guard = "if: github.ref == 'refs/heads/master'"
    assert guard in job.split("Archive master build tree", 1)[1].split("run:", 1)[0]
    assert guard in job.split("qt-tree.tar.zst build", 1)[1].split("with:", 1)[0]
    assert "actions/cache/save" not in job
    assert gate.index("--merge-qt") < gate.index("id: cache_prep") < gate.index("id: cache_save")
    assert guard + " && steps.cache_prep.outcome == 'success'" in gate
    assert gate.count("actions/cache/save") == 1
    assert "if: always() && (github.event_name == 'workflow_dispatch' || needs.changes.outputs.cpp != 'false')" in job
    assert "- *sccache" in job and "- *rustcache" in job
    assert "PICTURA_SCCACHE_STATS=" in job and "python3 scripts/ci_qt_metrics.py" in gate
    runner = (root / "scripts/test-report.sh").read_text(encoding="utf-8")
    assert runner.index('[ "$tail_rc" -eq 0 ]') < runner.index(
        "timeout --signal=KILL 15s sccache --show-stats --stats-format=json"
    ) < runner.index('mv -- "$tmp/sccache.json" "$PICTURA_SCCACHE_STATS"') < runner.index(
        "start_stage ctest "
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--cache-policy", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        check_policy()
        check_stats()
        check_report()
        check_workflow()
        print("ci_qt_metrics: self-check OK")
    elif args.cache_policy:
        publish_policy(os.environ)
    else:
        publish(Path(os.environ["RUNNER_TEMP"]), os.environ)
