#!/usr/bin/env python3
"""Read the workspace nextest build's existing Cargo and CXX-Qt evidence."""

from collections import Counter
from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import re
import sys
import tempfile


HTML = Path("cargo-timings/cargo-timing.html")
INIT = "libcxx-qt-call-init-crate_pictura_app.a"
ARCHIVE = "libpictura_app-cxxqt-generated.a"
NOTE = (
    "Bounds use file modification times in CXX-Qt 0.10 build order. "
    "They include scheduling delays and may overlap. Do not sum them or infer CPU time."
)


def cargo_window(html):
    text = html.read_text()
    start = re.search(r"Build start:</td>\s*<td>([^<]+)", text)
    if not start or "const UNIT_DATA = " not in text:
        raise ValueError("unrecognized Cargo timing report")
    epoch = datetime.fromisoformat(start[1].replace("Z", "+00:00")).timestamp()
    units, _ = json.JSONDecoder().raw_decode(text.split("const UNIT_DATA = ", 1)[1].lstrip())
    runs = [u for u in units if u["name"] == "pictura_app" and u["mode"] == "run-custom-build"]
    if len(runs) != 1:
        raise ValueError(f"expected one pictura_app build-script run, found {len(runs)}")
    offset, duration = float(runs[0]["start"]), float(runs[0]["duration"])
    if not (0 <= offset < math.inf and 0 < duration < math.inf):
        raise ValueError("invalid Cargo unit timing")
    return epoch + offset, duration


def current_build(target, start, duration):
    matches = []
    for stamp in (target / "debug/build").glob("pictura_app-*/invoked.timestamp"):
        root = stamp.parent
        end = root / "root-output"
        if not end.is_file():
            continue
        first, last = stamp.stat().st_mtime, end.stat().st_mtime
        # Cargo rounds UNIT_DATA and records the markers outside process execution.
        if (first < last and abs(first - start) <= 1
                and abs(last - (start + duration)) <= 1):
            matches.append((root / "out", first, last))
    if len(matches) != 1:
        raise ValueError(f"expected one current build directory, found {len(matches)}")
    return matches[0]


def milestones(out, first, last):
    # CxxQtBuilder::build emits bridges, runs moc, builds the call initializer,
    # then passes the full source list to cc. Objects can finish in any order.
    groups = {
        "generated": (out / "cxxqtgen").rglob("*.cpp"),
        "moc": (out / "moc").glob("moc_*.cpp"),
        "initializer_archive": [out / INIT],
        "objects": (p for p in out.glob("*.o") if not p.name.endswith("-call-initializers.o")),
        "bridge_archive": [out / ARCHIVE],
    }
    stamps = {}
    pending = Counter()
    previous = first
    for name, files in groups.items():
        times = []
        for path in files:
            meta = path.stat()
            # moc emits an empty translation unit for headers without relevant classes.
            if first <= meta.st_mtime <= last and (meta.st_size or name == "moc"):
                times.append(meta.st_mtime)
                if name in ("generated", "moc"):
                    pending[path.stem] += 1
                elif name == "objects":
                    # cc prefixes object names with a source-directory hash.
                    pending[re.sub(r"^[0-9a-f]+-", "", path.stem)] -= 1
        if not times or min(times) < previous:
            raise ValueError(f"{name} missing, stale or out of order")
        stamps[name] = dict(count=len(times), first_s=min(times) - first, last_s=max(times) - first)
        previous = max(times)

    generated, moc, initializer, objects, archive = stamps.values()
    if any(count > 0 for count in pending.values()):
        raise ValueError("incomplete set of compiled bridge objects")

    def span(group):
        return group["last_s"] - group["first_s"]

    bounds = {
        "Bridge generation": [span(generated), moc["first_s"]],
        "Qt moc": [span(moc), initializer["last_s"] - generated["last_s"]],
        "C++ compilation and archiving": [
            archive["last_s"] - objects["first_s"], last - first - initializer["last_s"]
        ],
    }
    return stamps, bounds


def collect(target):
    result = {"cargo_build_script_s": None, "milestones_since_invocation_s": None,
              "bounds_s": None, "note": NOTE}
    try:
        start, duration = cargo_window(target / HTML)
        result["cargo_build_script_s"] = duration
        stamps, bounds = milestones(*current_build(target, start, duration))
        result.update(milestones_since_invocation_s=stamps, bounds_s=bounds)
    except (OSError, ValueError, TypeError, KeyError, OverflowError) as exc:
        result["unavailable"] = str(exc)
    return result


def summary(result):
    lines = ["### pictura_app bridge build", ""]
    duration = result["cargo_build_script_s"]
    if duration is not None:
        lines.append(f"Cargo build-script execution took {duration:.2f} s.")
    if result["bounds_s"]:
        lines += ["", "| Stage | Lower bound | Upper bound |", "|---|---:|---:|"]
        for name, (low, high) in result["bounds_s"].items():
            lines.append(f"| {name} | {low:.2f} s | {high:.2f} s |")
        lines += ["", NOTE]
    else:
        lines.append(f"Bridge breakdown unavailable ({result['unavailable']}).")
    return "\n".join(lines) + "\n"


def fixture(target):
    start = 1_800_000_000
    date = datetime.fromtimestamp(start - 3, timezone.utc).isoformat()
    unit = dict(name="pictura_app", mode="run-custom-build", start=3, duration=20)
    (target / HTML).parent.mkdir()
    (target / HTML).write_text(
        f"<td>Build start:</td><td>{date}</td>\nconst UNIT_DATA = {json.dumps([unit])};"
    )
    root = target / "debug/build/pictura_app-abcd"
    files = {
        "invoked.timestamp": 0, "root-output": 20,
        "out/cxxqtgen/src/a.cpp": 1, "out/cxxqtgen/src/b.cpp": 3,
        "out/moc/moc_a.cpp": 4, "out/moc/moc_b.cpp": 6,
        "out/id-call-initializers.o": 7, f"out/{INIT}": 8,
        "out/a.o": 10, "out/b.o": 12, "out/moc_a.o": 14, "out/moc_b.o": 17,
        "out/ae162dcb136f690d-public-initializer.o": 16,
        "out/stale.o": -50, f"out/{ARCHIVE}": 19,
    }
    for path, offset in files.items():
        file = root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(b"" if path == "out/moc/moc_a.cpp" else b"x")
        os.utime(file, (start + offset, start + offset))
    return root


def test_bridge_timings():
    with tempfile.TemporaryDirectory() as tmp:
        target = Path(tmp)
        fixture(target)
        data = collect(target)
        assert data["cargo_build_script_s"] == 20
        assert data["milestones_since_invocation_s"]["moc"]["count"] == 2
        assert data["milestones_since_invocation_s"]["objects"]["count"] == 5
        assert list(data["bounds_s"].values()) == [[2, 4], [2, 5], [9, 12]]
        assert "20.00 s" in summary(data)


def test_missing_evidence():
    with tempfile.TemporaryDirectory() as tmp:
        target = Path(tmp)
        assert collect(target)["cargo_build_script_s"] is None
        root = fixture(target)
        (root / "out/a.o").unlink()
        data = collect(target)
        assert data["cargo_build_script_s"] == 20 and data["bounds_s"] is None
        os.utime(root / "invoked.timestamp", (1, 1))
        assert "found 0" in collect(target)["unavailable"]
        (target / HTML).write_text("truncated")
        assert "unavailable" in summary(collect(target))


def main():
    if sys.argv[1:] == ["--self-check"]:
        test_bridge_timings()
        test_missing_evidence()
        print("ci_bridge_timings: ok")
        return
    target = Path("target")
    data = collect(target)
    report = summary(data)
    print(report)
    target.mkdir(exist_ok=True)
    (target / "ci-bridge-timings.json").write_text(json.dumps(data, indent=2) + "\n")
    if path := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(path, "a") as stream:
            stream.write(report)


if __name__ == "__main__":
    try:
        main()
    except OSError as exc:
        if sys.argv[1:] == ["--self-check"]:
            raise
        print(f"Bridge timing report unavailable ({exc})", file=sys.stderr)
