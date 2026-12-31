#!/usr/bin/env python3
"""Package, run and collect the four Linux Qt CI shards."""

import argparse
from collections import Counter
import json
import math
import os
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET


RUNNERS = 4
SLOTS = 4
ARCHIVE = Path("qt-runtime.tar.zst")
BUILD = Path("build").resolve()
COSTS = Path(__file__).with_name("ci_qt_costs.json")
FIXTURES = {"filter", "format", "import", "initcap", "longname", "network", "oldabi", "panic"}


def registration(build):
    tests = json.loads((build / "qt-ctest.json").read_text())["tests"]
    names = [row["name"] for row in tests]
    if len(set(names)) != len(names) or len(names) < RUNNERS:
        raise ValueError("duplicate or insufficient CTest entries")
    for row in tests:
        name = row["name"]
        if not re.fullmatch(r"tst_[A-Za-z0-9_]+", name):
            raise ValueError(f"unexpected CTest name {name!r}")
        report = build / "qt-test-results" / f"{name}.xml"
        if f"{report},junitxml" not in row["command"]:
            raise ValueError(f"{name}: expected JUnit output at {report}")
    return tests


def partition(tests, costs):
    fallback = statistics.median(costs.values())
    weights = {}
    for test in tests:
        serial = any(p["name"] == "RUN_SERIAL" and p["value"]
                     for p in test.get("properties", []))
        name = test["name"]
        weights[name] = costs.get(name, fallback) * (SLOTS if serial else 1)
    groups = [[] for _ in range(RUNNERS)]
    loads = [0.0] * RUNNERS
    for name in sorted(weights, key=lambda n: (-weights[n], n)):
        index = loads.index(min(loads))
        groups[index].append(name)
        loads[index] += weights[name]
    return groups


def assignments(build):
    costs = json.loads(COSTS.read_text())["seconds"]
    return partition(registration(build), costs), costs


def package(build, archive):
    binaries = {Path(test["command"][0]) for test in registration(build)}
    binaries.update((build / "pictura", build / "libpictura_shell.so"))
    fixtures = list(build.glob("cargo/build/*/dev-app/build/pictura-plugin-*/out/fixtures/libfixture_*.so"))
    missing = FIXTURES - {path.stem.removeprefix("libfixture_") for path in fixtures}
    if missing:
        raise ValueError(f"missing Plugin SDK libraries: {sorted(missing)}")
    with tempfile.TemporaryDirectory() as tmp:
        stage = Path(tmp) / "build"
        for binary in sorted(binaries):
            dest = stage / binary.relative_to(build)
            dest.parent.mkdir(parents=True, exist_ok=True)
            subprocess.run(["objcopy", "--strip-debug", binary, dest], check=True)
        for artwork in ("artwork", "crates/pictura-app/cpp/tests/artwork"):
            shutil.copytree(build / artwork, stage / artwork)
        for path in [build / "qt-ctest.json", *fixtures, *build.rglob("CTestTestfile.cmake")]:
            dest = stage / path.relative_to(build)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, dest)
        subprocess.run(["tar", "--zstd", "-cf", archive, "-C", tmp, "build"], check=True)


def clean_reports(build):
    reports = build / "qt-test-results"
    reports.mkdir(parents=True, exist_ok=True)
    for path in reports.glob("*.xml"):
        path.unlink()
    return reports


def run(index):
    out = Path("shard").resolve()
    out.mkdir()
    subprocess.run(["tar", "--zstd", "-xf", ARCHIVE], check=True)
    groups, costs = assignments(BUILD)
    names = groups[index]
    # Keep completed XML in the artifact directory even if CTest is interrupted.
    reports = out / "qt-test-results"
    reports.mkdir()
    (BUILD / "qt-test-results").symlink_to(reports, target_is_directory=True)
    # Seed CTest's scheduling history without inheriting failures from the build cache.
    history = BUILD / "Testing/Temporary/CTestCostData.txt"
    history.parent.mkdir(parents=True, exist_ok=True)
    fallback = statistics.median(costs.values())
    history.write_text("".join(f"{n} 1 {costs.get(n, fallback)}\n" for n in names) + "---\n")
    pattern = "^(" + "|".join(names) + ")$"
    started = time.time()
    result = subprocess.run([
        "ctest", "--test-dir", BUILD, "-j", str(SLOTS), "-R", pattern,
        "--no-tests=error", "--output-on-failure", "--output-junit", out / "ctest.xml",
    ])
    summary = dict(index=index, started_at=started, finished_at=time.time(),
                   exit_code=result.returncode, entries=names)
    (out / "summary.json").write_text(json.dumps(summary, indent=2))
    return result.returncode


def merge(build, shards):
    groups, _ = assignments(build)
    reports = clean_reports(build)
    errors = []
    summaries = []
    merged = ET.Element("testsuite", name="CTest")
    for index, names in enumerate(groups):
        folder = shards / str(index)
        try:
            summary = json.loads((folder / "summary.json").read_text())
            if not 0 < summary["started_at"] <= summary["finished_at"] < math.inf:
                raise ValueError("invalid timestamps")
            if (summary["index"] != index or summary["entries"] != names
                    or summary["exit_code"] != 0):
                errors.append(f"shard {index}: unsuccessful or inconsistent summary")
            summaries.append(summary)
        except (OSError, ValueError, KeyError, TypeError) as exc:
            errors.append(f"shard {index}: invalid summary: {exc}")
        try:
            root = ET.parse(folder / "ctest.xml").getroot()
            rows = root.findall("testcase")
            if any(root.get(key, "0") != "0" for key in ("failures", "errors", "disabled", "skipped")):
                errors.append(f"shard {index}: CTest reported failures or skipped entries")
            if (root.tag != "testsuite" or root.get("tests", str(len(rows))) != str(len(rows))
                    or Counter(r.get("name") for r in rows) != Counter(names)):
                errors.append(f"shard {index}: CTest entries differ from assignment")
            merged.extend(rows)
            for row in rows:
                if (row.get("status") != "run" or not 0 <= float(row.get("time", "")) < math.inf
                        or any(row.find(tag) is not None for tag in ("failure", "error", "skipped"))):
                    errors.append(f"shard {index}: failed, skipped or invalid {row.get('name')}")
        except (OSError, ValueError, ET.ParseError) as exc:
            errors.append(f"shard {index}: invalid CTest report: {exc}")
        directory = folder / "qt-test-results"
        actual = {p.stem for p in directory.glob("*.xml")}
        if actual != set(names):
            errors.append(f"shard {index}: unexpected or missing Qt XML: {sorted(actual ^ set(names))}")
        for name in sorted(actual.intersection(names)):
            path = directory / f"{name}.xml"
            shutil.copy2(path, reports / path.name)
            try:
                suite = ET.parse(path).getroot()
                # Individual Qt cases may legitimately skip on a headless runner.
                cases = suite.findall("testcase")
                if (suite.tag != "testsuite" or not cases
                        or suite.get("tests", str(len(cases))) != str(len(cases))
                        or suite.get("failures", "0") != "0" or suite.get("errors", "0") != "0"
                        or suite.find(".//failure") is not None or suite.find(".//error") is not None):
                    errors.append(f"{name}: failed or invalid Qt suite")
            except (OSError, ET.ParseError) as exc:
                errors.append(f"{name}: invalid Qt XML: {exc}")
    merged.set("tests", str(len(merged)))
    for tag in ("failure", "error", "skipped"):
        merged.set(tag if tag == "skipped" else tag + "s", str(len(merged.findall(f"testcase/{tag}"))))
    ET.ElementTree(merged).write(build / "ctest-junit.xml", encoding="utf-8", xml_declaration=True)
    metrics = dict(finished_at=max((s["finished_at"] for s in summaries), default=None),
                   started_at=min((s["started_at"] for s in summaries), default=None),
                   shards=summaries, errors=errors)
    (build / "qt-shard-metrics.json").write_text(json.dumps(metrics, indent=2))
    return errors


def test_partition():
    tests = [{"name": f"tst_{i}"} for i in range(8)]
    tests[0]["properties"] = [{"name": "RUN_SERIAL", "value": True}]
    costs = {"tst_0": 3, "tst_1": 10, "tst_2": 1}
    groups = partition(tests, costs)
    assert groups == partition(reversed(tests), costs)
    assert groups[0] == ["tst_0"]
    assert sorted(n for group in groups for n in group) == sorted(t["name"] for t in tests)
    assert all(groups)


def fixture(build):
    build.mkdir()
    tests = []
    for index in range(RUNNERS):
        name = f"tst_fixture_{index}"
        report = build / "qt-test-results" / f"{name}.xml"
        tests.append(dict(name=name, command=[str(build / "driver"), "-o", f"{report},junitxml"]))
    (build / "qt-ctest.json").write_text(json.dumps(dict(tests=tests)))


def test_runtime():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        build = root / "build"
        fixture(build)
        for name in ("driver", "pictura", "libpictura_shell.so"):
            shutil.copy2("/bin/true", build / name)
        for path in ("artwork", "crates/pictura-app/cpp/tests/artwork"):
            (build / path).mkdir(parents=True)
            (build / path / "test.png").touch()
        (build / "CTestTestfile.cmake").touch()
        (clean_reports(build) / "stale.xml").touch()
        libraries = Path("cargo/build/arch/dev-app/build/pictura-plugin-test/out/fixtures")
        (build / libraries).mkdir(parents=True)
        for name in FIXTURES:
            (build / libraries / f"libfixture_{name}.so").touch()
        archive = root / ARCHIVE
        package(build, archive)
        extracted = root / "copy"
        extracted.mkdir()
        subprocess.run(["tar", "--zstd", "-xf", archive, "-C", extracted], check=True)
        tree = extracted / "build"
        assert (tree / "driver").stat().st_mode & 0o111
        assert (build / "driver").read_bytes() == Path("/bin/true").read_bytes()
        assert len(list((tree / libraries).glob("*.so"))) == len(FIXTURES)
        assert not (tree / "qt-test-results").exists()
        assert (tree / "CTestTestfile.cmake").exists()
        assert (tree / "crates/pictura-app/cpp/tests/artwork/test.png").exists()


def sample_outputs(root):
    build = root / "build"
    fixture(build)
    groups, _ = assignments(build)
    for index, names in enumerate(groups):
        folder = root / "shards" / str(index)
        reports = folder / "qt-test-results"
        reports.mkdir(parents=True)
        summary = dict(index=index, started_at=10, finished_at=20-index, exit_code=0, entries=names)
        (folder / "summary.json").write_text(json.dumps(summary))
        (folder / "ctest.xml").write_text(
            f'<testsuite><testcase name="{names[0]}" status="run" time="1.5"/></testsuite>')
        (reports / f"{names[0]}.xml").write_text(
            '<testsuite><testcase name="gpu"><skipped/></testcase></testsuite>')
    return build, root / "shards"


def test_merge():
    with tempfile.TemporaryDirectory() as tmp:
        build, shards = sample_outputs(Path(tmp))
        (clean_reports(build) / "stale.xml").touch()
        assert not merge(build, shards)
        assert json.loads((build / "qt-shard-metrics.json").read_text())["finished_at"] == 20
        assert len(list((build / "qt-test-results").glob("*.xml"))) == RUNNERS
        rows = ET.parse(build / "ctest-junit.xml").findall("testcase")
        assert [row.get("time") for row in rows] == ["1.5"] * RUNNERS


def test_failures():
    with tempfile.TemporaryDirectory() as tmp:
        build, shards = sample_outputs(Path(tmp))
        folder = shards / "0"
        xml = folder / "ctest.xml"
        good = xml.read_text()
        for bad in ("", good.replace('status="run"', 'status="notrun"'),
                    good.replace("</testsuite>", '<testcase name="tst_fixture_0"/></testsuite>')):
            xml.write_text(bad)
            assert merge(build, shards)
        xml.write_text(good)
        summary = folder / "summary.json"
        original = json.loads(summary.read_text())
        summary.write_text(json.dumps(dict(original, exit_code=8)))
        assert merge(build, shards)
        summary.write_text(json.dumps(original))
        qt = next((folder / "qt-test-results").glob("*.xml"))
        qt.write_text('<testsuite tests="27"><testcase name="truncated"/></testsuite>')
        assert merge(build, shards)
        qt.write_text("<testsuite/>")
        assert merge(build, shards)
        qt.unlink()
        assert merge(build, shards)
        assert not (build / "qt-test-results" / qt.name).exists()
        shutil.rmtree(folder)
        assert merge(build, shards)
        assert len(ET.parse(build / "ctest-junit.xml").findall("testcase")) == RUNNERS - 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    commands = parser.add_subparsers(dest="action")
    commands.add_parser("package")
    commands.add_parser("run").add_argument("--index", type=int, choices=range(RUNNERS), required=True)
    commands.add_parser("merge")
    args = parser.parse_args()
    if args.self_check:
        for check in (test_partition, test_runtime, test_merge, test_failures):
            if (check is test_runtime and not os.getenv("CI")
                    and (sys.platform != "linux" or not all(shutil.which(tool)
                         for tool in ("tar", "zstd", "objcopy")))):
                print("ci_qt_shards: skipped test_runtime (requires Linux, tar, zstd and objcopy)")
                continue
            check()
            print(f"ci_qt_shards: ok {check.__name__}")
    elif args.action == "package":
        package(BUILD, ARCHIVE)
    elif args.action == "run":
        return run(args.index)
    elif args.action == "merge":
        errors = merge(BUILD, Path("shards"))
        for error in errors:
            print(error, file=sys.stderr)
        return int(bool(errors))
    else:
        parser.error("specify package, run, merge or --self-check")
    return 0


if __name__ == "__main__":
    sys.exit(main())
