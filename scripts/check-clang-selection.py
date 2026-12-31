#!/usr/bin/env python3
"""Exercise the Linux compiler preference and inspect the Clang CI build."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MODULE = ROOT / "cmake/PreferClang23.cmake"


def probe(drivers, expected="", *, settings=None, environment=None, cached=False):
    """Run just the pre-project module with a controlled PATH and no real compiler."""
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        for name, version in drivers.items():
            path = root / name
            path.write_text(f"#!/bin/sh\necho 'Ubuntu clang version {abs(version)}.0.1'\n"
                            f"exit {int(version < 0)}\n")
            path.chmod(0o755)
        if cached:
            (root / "CMakeCache.txt").touch()
        script = root / "probe.cmake"
        defines = "".join(f'set({key} "{value}")\n' for key, value in (settings or {}).items())
        script.write_text(
            'cmake_minimum_required(VERSION 3.24)\n'
            'set(CMAKE_HOST_SYSTEM_NAME "Linux")\n'
            f'{defines}include("{MODULE}")\n'
            'file(WRITE "chosen" "${CMAKE_CXX_COMPILER}")\n'
        )
        env = os.environ.copy()
        for key in ("CXX", "CMAKE_TOOLCHAIN_FILE", "CMAKE_BUILD_TYPE"):
            env.pop(key, None)
        env.update(environment or {})
        env["PATH"] = directory
        subprocess.run([shutil.which("cmake"), "-P", script],
                       cwd=root, env=env, check=True)
        chosen = (root / "chosen").read_text()
        wanted = str(root / expected) if expected else ""
        if chosen != wanted:
            raise AssertionError(f"{drivers=} {settings=} {environment=} {cached=} "
                                 f"expected {wanted!r}, got {chosen!r}")


def check_preference():
    probe({"clang++-23": 23, "clang++": 23}, "clang++-23")
    probe({"clang++": 23}, "clang++", settings={"CMAKE_BUILD_TYPE": "Release"})
    probe({"clang++-23": 22, "clang++": 23}, "clang++",
          settings={"BUILD_TESTING": "ON", "CMAKE_BUILD_TYPE": "RelWithDebInfo"})


def check_fallback():
    probe({})
    probe({"clang++-23": 22, "clang++": 24})
    probe({"clang++-23": -23})


def check_exclusions():
    drivers = {"clang++-23": 23}
    probe(drivers, "/usr/bin/g++", settings={"CMAKE_CXX_COMPILER": "/usr/bin/g++"})
    probe(drivers, cached=True)
    for key, value in [
        ("BUILD_TESTING", "OFF"), ("CMAKE_BUILD_TYPE", "Debug"),
        ("CMAKE_BUILD_TYPE", "MinSizeRel"), ("CMAKE_TOOLCHAIN_FILE", "cross.cmake"),
        ("CMAKE_HOST_SYSTEM_NAME", "Darwin"), ("CMAKE_SYSTEM_NAME", "Linux"),
        ("CMAKE_CXX_COMPILER_TARGET", "aarch64-linux-gnu"), ("CMAKE_SYSROOT", "/sysroot"),
        ("CMAKE_CONFIGURATION_TYPES", "Debug;Release"),
    ]:
        probe(drivers, settings={key: value})
    for key, value in [("CXX", "g++"), ("CMAKE_TOOLCHAIN_FILE", "cross.cmake"),
                       ("CMAKE_BUILD_TYPE", "Debug")]:
        probe(drivers, environment={key: value})


def check_compiler(build):
    (config,) = (build / "CMakeFiles").glob("*/CMakeCXXCompiler.cmake")
    contents = config.read_text()
    if ('set(CMAKE_CXX_COMPILER_ID "Clang")' not in contents
            or 'set(CMAKE_CXX_COMPILER_VERSION "23.' not in contents):
        raise AssertionError(f"Expected Clang 23 in {config}")
    compiler = re.search(r'set\(CMAKE_CXX_COMPILER "([^"]+)"\)', contents).group(1)
    bridge = f"CXX_x86_64_unknown_linux_gnu={compiler}"
    with (build / "build.ninja").open() as ninja:
        if not any(bridge in line.split() for line in ninja if "pictura_app" in line):
            raise AssertionError(f"Missing Cargo bridge setting {bridge}")


def check_scheduling(build):
    report = subprocess.check_output(["ctest", "--test-dir", build, "--show-only=json-v1"])
    tests = {test["name"]: test for test in json.loads(report)["tests"]}
    for name, timeout in [("tst_recovery", 120), ("tst_rtl_interface_layout", 240),
                          ("tst_ui_localization", 240)]:
        props = {p["name"]: p["value"] for p in tests[name]["properties"]}
        if not props.get("RUN_SERIAL") or props["TIMEOUT"] != timeout:
            raise AssertionError(f"Expected serial {name} with timeout {timeout}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--self-check", action="store_true")
    mode.add_argument("--build-dir", type=Path)
    args = parser.parse_args()
    if args.self_check:
        check_preference()
        check_fallback()
        check_exclusions()
    else:
        check_compiler(args.build_dir)
        check_scheduling(args.build_dir)
