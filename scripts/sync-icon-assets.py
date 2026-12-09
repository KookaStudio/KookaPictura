#!/usr/bin/env python3
"""Regenerate derivatives of the desktop icon map."""
import argparse
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from icon_catalog import APP_MAP, icon_asset, load_map

ROOT = Path(__file__).resolve().parents[1]


def generation_outputs(root: Path, manifest: dict) -> dict[Path, bytes]:
    entries = manifest["bindings"]
    down = (root / icon_asset("chevron.down", entries)).read_text(encoding="utf-8")
    outputs = {}
    for suffix, color in (("", "#e0e0e0"), ("-light", "#2b2b2b"), ("-disabled", "#808080")):
        path = root / icon_asset(f"ui.select-chevron{suffix}", entries)
        outputs[path] = down.replace("currentColor", color).encode()
    for site_asset in sorted((root / "site/icons").glob("*.svg")):
        outputs[site_asset] = (root / icon_asset(site_asset.stem, entries)).read_bytes()
    lines = [
        "# Icon provenance", "",
        "Generated from the app icon map by `scripts/sync-icon-assets.py`.", "",
        "The map records the source, license, descriptions, and tags for every catalog entry.",
        "Project SVG artwork uses the project MIT artwork license. The GitHub and Discord",
        "glyphs retain their Simple Icons attribution under CC0-1.0.", "",
        "| App ID | Glyph | Render file | Source | License |",
        "|---|---|---|---|---|",
    ]
    for id, binding in sorted(entries.items()):
        glyph_id = binding["glyph"]
        glyph = manifest["glyphs"][glyph_id]
        lines.append(f"| `{id}` | `{glyph_id}` | `{binding['asset']}` | "
                     f"{glyph['source']} | {glyph['license']} |")
    outputs[root / "docs/dev/icon-provenance.md"] = ("\n".join(lines) + "\n").encode()
    return outputs


def check_generated_outputs(root: Path, manifest: dict) -> list[Path]:
    first = generation_outputs(root, manifest)
    if first != generation_outputs(root, manifest):
        raise ValueError("the artwork generator produced different results for the same catalog")
    return [path for path, data in first.items() if not path.is_file() or path.read_bytes() != data]


def self_check() -> None:
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        outputs = {
            "icons/down.svg": b'<svg fill="currentColor"/>\n',
            "ui/select-chevron.svg": b'',
            "ui/select-chevron-light.svg": b'',
            "ui/select-chevron-disabled.svg": b'',
        }
        for file in ("assets/icons", "site/icons", "docs/dev"):
            (root / file).mkdir(parents=True)
        (root / "assets/icons/down.svg").write_bytes(outputs["icons/down.svg"])
        (root / "site/icons/chevron.down.svg").write_bytes(b"old")
        manifest = {
            "bindings": {"chevron.down": {"asset": "icons/down.svg", "glyph": "down"}},
            "glyphs": {"down": {"source": "sol-study", "license": "MIT"}},
        }
        for filename in list(outputs)[1:]:
            manifest["bindings"]["ui." + Path(filename).stem] = {"asset": filename, "glyph": "down"}
        generated = generation_outputs(root, manifest)
        assert len(check_generated_outputs(root, manifest)) == 5
        for path, data in generated.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        assert not check_generated_outputs(root, manifest)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        self_check()
        return 0
    try:
        manifest = load_map(ROOT / APP_MAP)
        if args.check:
            stale = check_generated_outputs(ROOT, manifest)
            for path in stale:
                print(f"drift: {path.relative_to(ROOT)}", file=sys.stderr)
            return int(bool(stale))
        for path, data in generation_outputs(ROOT, manifest).items():
            if not path.is_file() or path.read_bytes() != data:
                path.write_bytes(data)
    except (OSError, KeyError, ValueError) as error:
        print(f"icon synchronization: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
