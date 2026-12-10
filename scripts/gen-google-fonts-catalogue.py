#!/usr/bin/env python3
"""Regenerate the Google Fonts catalogue the Type menu browses (#1442).

The catalogue is metadata only: each family's name, category, subsets,
licence, directory, font files and variable axes, read from the `METADATA.pb`
files of a pinned github.com/google/fonts commit. Font files are never
bundled; the app downloads the one a user installs from the same commit.

Regenerate with:
  git clone --filter=blob:none --no-checkout https://github.com/google/fonts.git
  git -C fonts checkout <commit>   # or a sparse checkout of '/*/*/METADATA.pb'
  python3 scripts/gen-google-fonts-catalogue.py fonts assets/google-fonts/catalogue.json

`--self-check` parses a built-in METADATA sample and exits non-zero on a
mismatch; it needs no checkout.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

REPOSITORY = "https://github.com/google/fonts"
RAW_BASE = "https://raw.githubusercontent.com/google/fonts/{commit}/"
LICENSE_DIRS = ("ofl", "apache", "ufl")
SKIPPED_SUBSETS = {"menu"}

TOKEN = re.compile(r'(?:\s|#[^\n]*+)*+(?:(\{)|(\})|([A-Za-z_][A-Za-z0-9_]*)\s*:?\s*|("(?:[^"\\]|\\.)*")|([-+0-9.eE]+|[A-Z_]+|true|false))')


ESCAPE = re.compile(r"\\(.)")


def unquote(token: str) -> str:
    return ESCAPE.sub(lambda m: {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)), token[1:-1])


def parse_text_proto(text: str) -> dict:
    """A protobuf text-format message as nested dicts of value lists."""
    root: dict = {}
    stack = [root]
    key = None
    pos = 0
    while pos < len(text):
        match = TOKEN.match(text, pos)
        if not match or match.end() == pos:
            if re.sub(r"#[^\n]*", "", text[pos:]).strip():
                raise ValueError(f"unparsed METADATA at offset {pos}: {text[pos:pos + 40]!r}")
            break
        pos = match.end()
        opening, closing, ident, string, scalar = match.groups()
        if opening:
            child: dict = {}
            stack[-1].setdefault(key, []).append(child)
            stack.append(child)
            key = None
        elif closing:
            stack.pop()
        elif key is None and ident is not None:
            key = ident
        elif string is not None:
            stack[-1].setdefault(key, []).append(unquote(string))
            key = None
        else:
            value = scalar if scalar is not None else ident
            stack[-1].setdefault(key, []).append(value)
            key = None
    return root


def first(message: dict, field: str, default=None):
    values = message.get(field)
    return values[0] if values else default


def family_entry(directory: str, metadata: dict, files_in_dir: set[str]) -> dict | None:
    name = first(metadata, "name")
    fonts = metadata.get("fonts", [])
    if not name or not fonts:
        return None
    licence_file = next(
        (f for f in ("OFL.txt", "LICENSE.txt", "UFL.txt", "LICENCE.txt") if f in files_in_dir), ""
    )
    files = []
    for font in fonts:
        filename = first(font, "filename", "")
        if files_in_dir and filename not in files_in_dir:
            continue
        files.append(
            [
                filename,
                1 if first(font, "style", "normal") == "italic" else 0,
                int(float(first(font, "weight", "400"))),
                first(font, "post_script_name", ""),
            ]
        )
    if not files or not licence_file:
        return None
    axes = [
        [first(axis, "tag", ""), float(first(axis, "min_value", "0")), float(first(axis, "max_value", "0"))]
        for axis in metadata.get("axes", [])
    ]
    entry = {
        "name": name,
        "category": [c for c in metadata.get("category", [])],
        "dir": directory,
        "license": first(metadata, "license", ""),
        "licenseFile": licence_file,
        "designer": first(metadata, "designer", ""),
        "subsets": [s for s in metadata.get("subsets", []) if s not in SKIPPED_SUBSETS],
        "files": files,
    }
    if axes:
        entry["axes"] = axes
    return entry


def tree_files(checkout: Path) -> dict[str, set[str]]:
    """Every family directory's file names at HEAD, without needing blobs."""
    listing = subprocess.run(
        ["git", "-C", str(checkout), "ls-tree", "-r", "--name-only", "HEAD", *LICENSE_DIRS],
        check=True,
        capture_output=True,
        text=True,
    ).stdout
    out: dict[str, set[str]] = {}
    for path in listing.splitlines():
        parts = path.split("/")
        if len(parts) == 3:
            out.setdefault(f"{parts[0]}/{parts[1]}", set()).add(parts[2])
    return out


def build(checkout: Path) -> dict:
    commit = subprocess.run(
        ["git", "-C", str(checkout), "rev-parse", "HEAD"], check=True, capture_output=True, text=True
    ).stdout.strip()
    date = subprocess.run(
        ["git", "-C", str(checkout), "log", "-1", "--format=%cs"], check=True, capture_output=True, text=True
    ).stdout.strip()
    files = tree_files(checkout)
    families = []
    for directory in sorted(files):
        metadata_path = checkout / directory / "METADATA.pb"
        if not metadata_path.exists():
            continue
        entry = family_entry(directory, parse_text_proto(metadata_path.read_text("utf-8")), files[directory])
        if entry:
            families.append(entry)
    families.sort(key=lambda f: f["name"].lower())
    return {
        "source": {
            "repository": REPOSITORY,
            "commit": commit,
            "date": date,
            "base": RAW_BASE.format(commit=commit),
        },
        "families": families,
    }


SAMPLE = """
name: "Sample Sans"
designer: "Someone"
license: "OFL"
category: "SANS_SERIF"
fonts {
  name: "Sample Sans"
  style: "normal"
  weight: 400
  filename: "SampleSans[wght].ttf"
  post_script_name: "SampleSans-Regular"
  copyright: "Copyright {braces} \\"quoted\\" # not a comment"
}
fonts {
  name: "Sample Sans"
  style: "italic"
  weight: 400
  filename: "SampleSans-Italic[wght].ttf"
  post_script_name: "SampleSans-Italic"
}
subsets: "latin"
subsets: "menu"
axes {
  tag: "wght"
  min_value: 300.0
  max_value: 700.0
}
source { repository_url: "x" files { source_file: "a" dest_file: "b" } }
"""


def self_check() -> int:
    entry = family_entry(
        "ofl/samplesans",
        parse_text_proto(SAMPLE),
        {"SampleSans[wght].ttf", "SampleSans-Italic[wght].ttf", "OFL.txt"},
    )
    expected = {
        "name": "Sample Sans",
        "category": ["SANS_SERIF"],
        "dir": "ofl/samplesans",
        "license": "OFL",
        "licenseFile": "OFL.txt",
        "designer": "Someone",
        "subsets": ["latin"],
        "files": [
            ["SampleSans[wght].ttf", 0, 400, "SampleSans-Regular"],
            ["SampleSans-Italic[wght].ttf", 1, 400, "SampleSans-Italic"],
        ],
        "axes": [["wght", 300.0, 700.0]],
    }
    if entry != expected:
        print(f"self-check FAILED:\n{json.dumps(entry, indent=1)}", file=sys.stderr)
        return 1
    if family_entry("ofl/x", parse_text_proto(SAMPLE), {"SampleSans[wght].ttf"}) is not None:
        print("self-check FAILED: a family without a licence file was kept", file=sys.stderr)
        return 1
    print("self-check passed")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("checkout", nargs="?", type=Path)
    parser.add_argument("output", nargs="?", type=Path)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        return self_check()
    if not args.checkout or not args.output:
        parser.error("checkout and output are required")
    catalogue = build(args.checkout)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(
        json.dumps(catalogue, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8"
    )
    print(f"{len(catalogue['families'])} families at {catalogue['source']['commit']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
