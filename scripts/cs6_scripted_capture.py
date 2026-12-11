#!/usr/bin/env python3
"""Normalize the CS6 scripted-pattern captures for the Rust oracle (#1806).

The committed `.png` files under the fixture directory are untouched Photoshop
CS6 exports. This script validates them against the fixed source tile, writes a
raw interleaved RGBA8 `.rgba` beside each, and records sizes and hashes in
`manifest.json`. It uses ImageMagick, the same tool the other image oracles use;
the Rust test never runs this script.

Usage:
    python3 scripts/cs6_scripted_capture.py [fixture-dir]
"""

from __future__ import annotations

import hashlib
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

TILE = "tile_geometry.png"
TILE_SIZE = (7, 5)

# canvas size per capture stem; None means "any size is reported but rejected".
REQUIRED = {
    "plain_256x256": (256, 256),
    "plain_257x193": (257, 193),
    "brick_256x256": (256, 256),
    "brick_257x193": (257, 193),
    "crossweave_256x256": (256, 256),
    "crossweave_257x193": (257, 193),
    "random_256x256_run1": (256, 256),
    "random_256x256_run2": (256, 256),
    "random_257x193": (257, 193),
    "spiral_256x256": (256, 256),
    "spiral_257x193": (257, 193),
    "symmetry_256x256": (256, 256),
    "symmetry_257x193": (257, 193),
}

STEM = re.compile(r"^(plain|brick|crossweave|random|spiral|symmetry)_(\d+)x(\d+)(?:_run(\d+))?$")


def magick(*args: str) -> bytes:
    return subprocess.run(["magick", *args], check=True, capture_output=True).stdout


def dimensions(path: Path) -> tuple[int, int]:
    out = magick("identify", "-format", "%w %h", str(path)).decode()
    width, height = (int(value) for value in out.split())
    return width, height


def rgba(path: Path) -> bytes:
    return magick(str(path), "-depth", "8", "rgba:-")


def expected_tile() -> bytes:
    width, height = TILE_SIZE
    pixels = bytearray()
    for y in range(height):
        for x in range(width):
            pixels += bytes(
                (
                    24 + 30 * x,
                    24 + 44 * y,
                    (x * 37 + y * 61 + 80) % 256,
                    255,
                )
            )
    for (x, y), colour in {
        (0, 0): (255, 0, 0),
        (width - 1, 0): (0, 255, 0),
        (0, height - 1): (0, 0, 255),
        (width - 1, height - 1): (255, 255, 255),
    }.items():
        offset = (y * width + x) * 4
        pixels[offset : offset + 4] = bytes((*colour, 255))
    return bytes(pixels)


def main() -> int:
    root = Path(sys.argv[1] if len(sys.argv) > 1 else "crates/pictura-paint/tests/fixtures/cs6-scripted")
    if not root.is_dir():
        print(f"not a directory: {root}", file=sys.stderr)
        return 2
    if shutil.which("magick") is None:
        print("ImageMagick `magick` is required", file=sys.stderr)
        return 2

    tile_path = root / TILE
    if not tile_path.is_file():
        print(f"missing source tile: {tile_path}", file=sys.stderr)
        return 2
    if dimensions(tile_path) != TILE_SIZE:
        print(f"{TILE}: expected {TILE_SIZE[0]}x{TILE_SIZE[1]}", file=sys.stderr)
        return 2
    actual = rgba(tile_path)
    if actual != expected_tile():
        print(f"{TILE}: pixels do not match the committed geometry tile", file=sys.stderr)
        return 2
    tile_raw = root / "tile_geometry.rgba"
    tile_raw.write_bytes(actual)

    manifest: dict[str, object] = {
        "tile": {
            "file": TILE,
            "rgba": tile_raw.name,
            "width": TILE_SIZE[0],
            "height": TILE_SIZE[1],
            "sha256": hashlib.sha256(tile_path.read_bytes()).hexdigest(),
            "rgba_sha256": hashlib.sha256(actual).hexdigest(),
        },
        "captures": {},
    }
    problems: list[str] = []
    found: set[str] = set()

    for png in sorted(root.glob("*.png")):
        if png.name.startswith("tile_geometry"):
            continue
        stem = png.stem
        match = STEM.match(stem)
        if match is None:
            problems.append(f"{png.name}: name does not match <script>_<W>x<H>[_runN]")
            continue
        if stem not in REQUIRED:
            problems.append(f"{png.name}: not one of the required captures")
            continue
        found.add(stem)
        width, height = dimensions(png)
        if (width, height) != REQUIRED[stem]:
            problems.append(f"{png.name}: canvas {width}x{height}, expected {REQUIRED[stem]}")
            continue
        raw = rgba(png)
        if len(raw) != width * height * 4:
            problems.append(f"{png.name}: raw RGBA has {len(raw)} bytes, expected {width * height * 4}")
            continue
        out = png.with_suffix(".rgba")
        out.write_bytes(raw)
        manifest["captures"][stem] = {
            "png": png.name,
            "rgba": out.name,
            "script": match.group(1),
            "width": width,
            "height": height,
            "run": int(match.group(4)) if match.group(4) else None,
            "png_sha256": hashlib.sha256(png.read_bytes()).hexdigest(),
            "rgba_sha256": hashlib.sha256(raw).hexdigest(),
        }

    missing = sorted(set(REQUIRED) - found)
    for stem in missing:
        problems.append(f"missing {stem}.png")
    (root / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")

    if problems:
        for problem in problems:
            print(problem, file=sys.stderr)
        return 1
    print(f"normalized {len(found)} captures in {root}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
