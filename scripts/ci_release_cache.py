#!/usr/bin/env python3
"""Exercise the Windows package cache and guard release PR write policy."""

import argparse
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1] / ".github"


def count(value):
    # sccache 0.18 groups by language. adv_counts subdivides the same requests.
    if isinstance(value, dict):
        return sum(count(n) for n in value["counts"].values())
    if type(value) is not int or value < 0:
        raise ValueError(f"invalid sccache counter: {value!r}")
    return value


def activity(snapshot, readonly):
    stats = snapshot.get("stats", snapshot)
    requests = count(stats.get("compile_requests", 0))
    hits = count(stats.get("cache_hits", 0))
    misses = count(stats.get("cache_misses", 0))
    writes = count(stats.get("cache_writes", 0))
    errors = count(stats.get("cache_errors", 0)) + count(stats.get("cache_timeouts", 0))
    write_errors = count(stats.get("cache_write_errors", 0))
    # Pinned 0.18.0 rejects a put after a read-only miss and can count it
    # as a write error. It does not expose effective_cache_mode.
    if not (readonly and "effective_cache_mode" not in snapshot and write_errors <= misses):
        errors += write_errors
    print(f"sccache requests={requests} hits={hits} misses={misses} writes={writes} errors={errors}")
    if errors or snapshot.get("effective_cache_mode", True) is None:
        return "sccache reported errors or no server"
    if readonly:
        # Older servers omit the mode. An explicit incompatible mode is a failure
        # even if a fully warm build happened to make no writes.
        mode = snapshot.get("effective_cache_mode", "READ_ONLY")
        if str(mode).upper().replace("_", "").replace("-", "") != "READONLY":
            return f"expected read-only access, got {mode}"
        if writes:
            return "sccache wrote objects during a read-only dry run"
        if not requests or not (hits or misses):
            return "no sccache lookup observed"
    elif not (writes or hits):
        return "no sccache writes or hits"
    return None


def windows():
    readonly = os.environ["GITHUB_EVENT_NAME"] == "pull_request"
    if readonly and os.environ.get("SCCACHE_GHA_RW_MODE") != "READ_ONLY":
        raise SystemExit("Windows dry run requires read-only compiler cache access")
    try:
        raw = subprocess.check_output(["sccache", "--show-stats", "--stats-format", "json"],
                                      timeout=30)
        problem = activity(json.loads(raw), readonly)
    except (OSError, ValueError, TypeError, KeyError, AttributeError, subprocess.SubprocessError) as error:
        problem = f"sccache statistics unavailable ({error})"
    if problem:
        if readonly:
            raise SystemExit(problem)
        print(f"::warning::{problem}")


def check_backend():
    cold = {"compile_requests": 3, "cache_misses": {"counts": {"C/C++": 3}}}
    assert activity({"stats": cold}, True) is None
    assert activity({"compile_requests": 1, "cache_hits": 1}, True) is None
    for patch in ({"compile_requests": 0}, {"cache_misses": 0}, {"cache_writes": 1},
                  {"cache_errors": {"counts": {"Rust": 1}}}, {"cache_write_errors": 4},
                  {"cache_timeouts": 1}):
        assert activity(cold | patch, True)
    rejected = cold | {"cache_write_errors": 3}
    assert activity({"stats": rejected}, True) is None
    assert activity({"stats": rejected, "effective_cache_mode": "READ_ONLY"}, True)
    assert activity({"stats": rejected}, False)
    assert activity({}, True)
    assert activity({"stats": cold, "effective_cache_mode": None}, True)
    assert activity({"stats": cold, "effective_cache_mode": "READ_WRITE"}, True)
    assert activity({"stats": cold, "effective_cache_mode": "READ_ONLY"}, True) is None
    assert activity(cold, False)
    assert activity(cold | {"cache_writes": 1}, False) is None


def check_workflows():
    ci = (ROOT / "workflows/ci.yml").read_text()
    assert ci.count("cache: ${{ github.event_name != 'pull_request' || github.head_ref != "
                    "'release-please--branches--master' }}") == 2
    for name in ("appimage", "linux-packages", "macos", "windows"):
        workflow = (ROOT / f"workflows/{name}.yml").read_text()
        assert "SCCACHE_GHA_RW_MODE: ${{ github.event_name == 'pull_request' && 'READ_ONLY' || 'READ_WRITE' }}" in workflow
        if name == "windows":
            assert "Smoke-check the portable archive" in workflow
            assert "Smoke-check the installer round-trip" in workflow
            assert "python scripts/ci_release_cache.py --windows" in workflow
    for platform in ("linux", "macos", "windows"):
        action = (ROOT / f"actions/{platform}-bundle/action.yml").read_text()
        if platform == "windows":
            assert "version: v0.18.0" in action
        for key in ("cache", "save-if"):
            assert key + ": ${{ github.event_name != 'pull_request' }}" in action


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--windows", action="store_true")
    mode.add_argument("--self-check", action="store_true")
    if parser.parse_args().windows:
        windows()
    else:
        check_backend()
        check_workflows()
