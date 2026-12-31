#!/usr/bin/env python3
"""Check the two nextest feature sets and their common required status."""

import argparse
from pathlib import Path
import re
import tomllib

ROOT = Path(__file__).resolve().parents[1]
WORKFLOWS = ROOT / ".github/workflows"


def check_profiles():
    manifest = tomllib.loads((ROOT / "Cargo.toml").read_text())
    profiles = manifest["profile"]
    packages = profiles["test"]["package"]
    assert packages["*"]["opt-level"] == 0
    locked = tomllib.loads((ROOT / "Cargo.lock").read_text())["package"]
    compression = {"flate2", "miniz_oxide", "zlib-rs"}
    assert compression <= {p["name"] for p in locked}
    for name in compression:
        assert packages[name]["opt-level"] == 2
        assert all(name not in p.get("package", {}) for k, p in profiles.items() if k != "test")
    for member in manifest["workspace"]["members"]:
        crate = tomllib.loads((ROOT / member / "Cargo.toml").read_text())
        if "lib" in crate:
            assert crate["lib"]["doctest"] is False, member


def check_workflow():
    text = (WORKFLOWS / "ci.yml").read_text()
    jobs = dict(re.findall(r"^  ([a-z-]+):\n(.*?)(?=^  [a-z-]+:\n|\Z)",
                           text.split("\njobs:\n", 1)[1], re.M | re.S))
    assert "push:\n    branches: [master]" in text and "  pull_request:" in text
    assert all("timeout-minutes:" in job for job in jobs.values())
    assert "cargo fmt --all --check" in jobs["lint"] and "cargo clippy" in jobs["lint"]
    for name in ("lint", "test-renderer", "test-workspace"):
        assert "needs: changes" in jobs[name]
        assert "if: always() && needs.changes.outputs.rust != 'false'" in jobs[name]
    for name, selection, key, artifact in (
        ("test-workspace", "--workspace", "test", "nextest-junit"),
        ("test-renderer", "-p pictura-render", "test-renderer", "renderer-junit"),
    ):
        job = jobs[name]
        assert re.findall(r"^ +cargo nextest run (.+)$", job, re.M) == [selection + " --timings"]
        assert "cargo test " not in job and "cargo build " not in job
        assert f"shared-key: {key}\n" in job
        assert f"name: {artifact}\n" in job
        assert "target/nextest/default/junit.xml" in job
        assert "test -s target/cargo-timings/cargo-timing.html" in job
        assert "target/cargo-timings/cargo-timing.html" in job.split("path: |", 1)[1]
        assert "PICTURA_ORACLE_SKIPS:" in job and "NODE_PATH:" in job
        for anchor in ("magick_cache", "magick", "psd", "agpsd", "oracle_report"):
            assert re.search(rf"^      - [*&]{anchor}$", job, re.M)
    gate = jobs["test"]
    assert "needs: [changes, test-workspace, test-renderer]" in gate
    assert "if: always()" in gate and "needs.changes.outputs.rust != 'false'" in gate
    assert "needs.changes.result == 'success' && needs.test-workspace.result == 'success' &&" in gate
    for name in ("test-workspace", "test-renderer"):
        assert f"needs.{name}.result == 'success'" in gate
    local = (ROOT / "scripts/test-report.sh").read_text()
    assert "cargo nextest run --workspace --no-fail-fast" in local
    assert "cargo test --doc" not in text + local
    assert "lld mold" in text and "- *apt" in jobs["qt-build"]
    for name in ("linux-packages", "appimage", "snap", "flatpak", "windows", "macos"):
        assert "github.head_ref == 'release-please--branches--master'" in (
            WORKFLOWS / f"{name}.yml").read_text()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true", required=True)
    parser.parse_args()
    check_profiles()
    check_workflow()
