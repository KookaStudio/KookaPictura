#!/usr/bin/env python3
"""Publish Qt build and sccache metrics from the shared executor."""
import argparse
import json
import os
from pathlib import Path
import re
import tempfile

from ci_build_cache import build_summary


def read_text(path):
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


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
    for name in ("hits", "misses", "hit_rate_percent", "rust_hits", "rust_misses",
                 "rust_hit_rate_percent", "cpp_hits", "cpp_misses", "cpp_hit_rate_percent",
                 "writes", "write_errors"):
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
        "writes": 2, "write_errors": 1,
    }
    stats["cache_hits"]["counts"] = {}
    stats["cache_misses"]["counts"] = {}
    assert parse_stats(json.dumps({"stats": stats, "effective_cache_mode": None})) is None
    assert parse_stats(json.dumps({"stats": stats}), "sccache: no server responded") is None
    idle = parse_stats(json.dumps({"stats": stats, "effective_cache_mode": "READ_WRITE"}))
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
        assert metrics["stage_ctest_seconds"] == 8
        assert metrics["restored_uncompressed_bytes"] == 0
        assert metrics["sccache_hits"] is None and "| sccache_hits | n/a |" in read_text(summary)


def check_workflow():
    root = Path(__file__).resolve().parents[1]
    workflow = (root / ".github/workflows/ci.yml").read_text(encoding="utf-8")
    assert "push:\n    branches: [master]" in workflow
    policy = workflow.split("SCCACHE_GHA_RW_MODE:", 1)[1].split("jobs:", 1)[0]
    assert workflow.count("SCCACHE_GHA_RW_MODE:") == 1
    expected = """
        >- ${{ (github.ref == 'refs/heads/master' ||
        (github.event_name == 'pull_request' &&
        github.event.pull_request.head.repo.full_name == github.repository &&
        github.event.pull_request.user.type == 'User' &&
        !endsWith(github.actor, '[bot]') &&
        contains(fromJSON('["OWNER","MEMBER","COLLABORATOR"]'),
        github.event.pull_request.author_association))) && 'READ_WRITE' || 'READ_ONLY' }}
    """
    assert policy.split() == expected.split()
    assert "SCCACHE_GHA_VERSION" not in workflow
    master = "${{ github.ref == 'refs/heads/master' }}"
    for block in workflow.split("uses: Swatinem/rust-cache@")[1:]:
        assert "save-if: " + master in block.split("\n\n", 1)[0]
    assert 'cache-targets: "false"\n          shared-key: linux-registry' in workflow
    gcc, clang = workflow.split("  qt-headless:\n", 1)[1].split("  qt-clang:\n", 1)
    assert "CXX: g++" in gcc and "-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON" in gcc
    assert "unset CXX" in clang and "CMAKE_DISABLE_PRECOMPILE_HEADERS" not in clang
    assert "actions/cache/" not in clang
    assert "if: " + master in gcc.split("id: cache_save", 1)[1].split("uses:", 1)[0]
    for job in (gcc, clang):
        assert "if: always() && (github.event_name == 'workflow_dispatch' || needs.changes.outputs.cpp != 'false')" in job
        assert "- *sccache" in job and "- *rustcache" in job
        assert "PICTURA_SCCACHE_STATS=" in job and "python3 scripts/ci_qt_metrics.py" in job
    runner = (root / "scripts/test-report.sh").read_text(encoding="utf-8")
    assert runner.index('[ "$tail_rc" -eq 0 ]') < runner.index(
        "timeout --signal=KILL 15s sccache --show-stats --stats-format=json"
    ) < runner.index('mv -- "$tmp/sccache.json" "$PICTURA_SCCACHE_STATS"') < runner.index(
        "start_stage ctest "
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    if parser.parse_args().self_check:
        check_stats()
        check_report()
        check_workflow()
        print("ci_qt_metrics: self-check OK")
    else:
        publish(Path(os.environ["RUNNER_TEMP"]), os.environ)
