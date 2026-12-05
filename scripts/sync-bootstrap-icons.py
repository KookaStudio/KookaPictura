#!/usr/bin/env python3
"""Synchronize desktop icon derivatives and provenance."""
from __future__ import annotations

import argparse
from collections import Counter
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

from icon_catalog import APP_MAP, ICON_DIR, icon_asset, resource_icons

ROOT = Path(__file__).resolve().parents[1]
SVG_NS = "http://www.w3.org/2000/svg"
ET.register_namespace("", SVG_NS)


def self_check() -> None:
    source = (
        '<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" '
        'class="bi bi-fixture" viewBox="0 0 16 16" fill="currentColor">'
        '<path fill-rule="evenodd" d="M1 1h14v14H1z"/></svg>'
    )
    converted = normalize(source)
    root = ET.fromstring(converted)
    assert root.attrib == {"viewBox": "0 0 24 24", "fill": "none"}
    assert root[0].attrib == {"transform": "scale(1.5)", "fill": "currentColor"}
    assert root[0][0].get("fill-rule") == "evenodd"
    assert converted == normalize(source)
    assert 'fill="#e0e0e0"' in normalize(source, "#e0e0e0")
    assert 'fill="#808080"' in normalize(source, "#808080")
    manifest = (
        "<RCC>\n  <qresource prefix=\"/\">\n"
        "    <file>icons/app.png</file>\n"
        "    <file>icons/second.svg</file>\n"
        "    <file>icons/panel.close.light.png</file>\n"
        "    <file>icons/first.svg</file>\n"
        "    <file>cursors/brush.svg</file>\n  </qresource>\n</RCC>\n"
    )
    entries = {"first": {"source": "original"}, "second": {"source": "original"}}
    assert resource_manifest(manifest, entries) == manifest
    entries = {
        "first": {"source": "original", "glyph": "plus"},
        "second": {"source": "original", "glyph": "plus", "asset": "first"},
    }
    aliased = manifest.replace(
        '<file>icons/second.svg</file>',
        '<file alias="icons/second.svg">icons/first.svg</file>',
    )
    assert resource_manifest(manifest, entries) == aliased
    assert resource_manifest(aliased, entries) == aliased
    try:
        resource_manifest(manifest, {"second": {}, "missing": {}})
    except ValueError:
        pass
    else:
        raise AssertionError("an inventory change must be reported")
    from tempfile import TemporaryDirectory

    with TemporaryDirectory() as tmp:
        target = Path(tmp) / "icon.svg"
        target.write_text("stale", encoding="utf-8")
        planned = {target: converted.encode()}
        assert drift(planned) == [target]
        assert target.read_text(encoding="utf-8") == "stale"
        target.write_bytes(planned[target])
        assert not drift(planned)


def normalize(source: str, color: str = "currentColor") -> str:
    upstream = ET.fromstring(source)
    if upstream.tag != f"{{{SVG_NS}}}svg" or upstream.get("viewBox") != "0 0 16 16":
        raise ValueError("expected a Bootstrap SVG on the 16-unit grid")
    svg = ET.Element(f"{{{SVG_NS}}}svg", {"viewBox": "0 0 24 24", "fill": "none"})
    geometry = ET.SubElement(svg, f"{{{SVG_NS}}}g", {
        "transform": "scale(1.5)", "fill": color,
    })
    geometry.extend(upstream)
    ET.indent(svg)
    return ET.tostring(svg, encoding="unicode") + "\n"


def resource_manifest(manifest: str, entries: dict) -> str:
    # Keep the existing positions of the PNGs and SVGs and the unrelated
    # resource lines, whose serialize order is part of the checked-in file.
    ids = [icon_id for icon_id, _ in resource_icons(ET.fromstring(manifest))]
    if len(set(ids)) != len(ids) or set(ids) != entries.keys():
        raise ValueError("Qt SVG resource inventory differs from the fixed icon IDs")
    def binding(match):
        public = match[2] or match[3]
        icon_id = public.removeprefix("icons/").removesuffix(".svg")
        # A QRC path is relative to assets/pictura.qrc.
        source = icon_asset(icon_id, entries).relative_to("assets").as_posix()
        alias = f' alias="{public}"' if source != public else ""
        return f"{match[1]}<file{alias}>{source}</file>"

    updated, count = re.subn(
        r'(?m)^([ \t]*)<file(?: alias="(icons/[^"]+\.svg)")?>(icons/[^<]+\.svg)</file>$',
        binding,
        manifest,
    )
    if count != len(ids):
        raise ValueError("Qt SVG resources must each occupy one file entry")
    return updated


def drift(outputs: dict[Path, bytes]) -> list[Path]:
    return [path for path, data in outputs.items()
            if not path.is_file() or path.read_bytes() != data]


def provenance_markdown(artwork: dict) -> str:
    pin = artwork["bootstrap"]
    entries = artwork["entries"]
    counts = Counter(record["source"].split(":")[0] for record in entries.values())
    lines = [
        "# Icon provenance and rename map",
        "",
        "Generated from `assets/icons/app-map.json` by "
        "`scripts/sync-bootstrap-icons.py`.",
        "",
        "## Icon artwork",
        "",
    ]
    if counts["bootstrap"] or counts["customized-bootstrap"]:
        lines += [
            f"- Bootstrap Icons {pin['version']} from commit `{pin['commit']}`. "
            "The MIT terms are in `LICENSES/Bootstrap-Icons-MIT.txt`.",
            f"- Pinned npm archive SHA-256 `{pin['sha256']}`.",
            "- Stock and adapted artwork retain their upstream slugs.",
        ]
    lines += [
        "- Project SVG drawings are attributed in `assets/PROVENANCE.md` and "
        "licensed under `LICENSES/Kooka-Pictura-Icons-MIT.txt`.",
    ]
    if counts["simple-icons"]:
        lines.append("- Brand glyphs from Simple Icons v15 are recorded under CC0-1.0.")
    lines += [
        "- The Qt loader supplies tint at render time.",
        "- Sol source glyphs are in `assets/icon-library/glyphs/`. Shared render "
        "assets keep each app ID through Qt resource aliases.",
        "- The website copies the corresponding desktop SVGs. The stylesheet "
        "uses the desktop Down geometry with fixed color variants.",
        "- The pre-migration icons are in `assets/icon-comparison/lucide.json`, with "
        "`assets/icons/lucide-map.json` and `LICENSES/Lucide.txt` as historical references.",
        "",
        f"## Inventory ({len(entries)} icons)",
        "",
    ]
    lines.extend(f"- `{kind}` · {count}" for kind, count in sorted(counts.items()))
    lines.extend(["", "| Pictura ID | Source | Sol glyph | Shared asset | Notes |", "|---|---|---|---|---|"])
    for icon_id, record in sorted(entries.items()):
        notes = record.get("notes", "").replace("|", r"\|")
        lines.append(f"| `{icon_id}` | `{record['source']}` | {record.get('glyph', '')} | "
                     f"{record.get('asset', '')} | {notes} |")
    return "\n".join(lines) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, help="icons directory in the pinned npm package")
    parser.add_argument("--check", action="store_true", help="report drift without writing")
    parser.add_argument("--self-check", action="store_true", help="run fixture checks")
    args = parser.parse_args()
    if args.self_check:
        self_check()
        print("sync-bootstrap-icons: self-check OK")
        return 0
    icons = ROOT / ICON_DIR
    try:
        artwork = json.loads((ROOT / APP_MAP).read_text(encoding="utf-8"))
        entries = artwork["entries"]
        if any(record["source"].startswith(("bootstrap:", "customized-bootstrap:"))
               for record in entries.values()):
            if args.source is None:
                parser.error("--source is required for Bootstrap-derived icons")
            version = json.loads((args.source.parent / "package.json").read_text(encoding="utf-8"))
            if version["name"] != "bootstrap-icons" or version["version"] != artwork["bootstrap"]["version"]:
                raise ValueError("source directory does not belong to the pinned Bootstrap Icons version")
        outputs = {}
        for icon_id, record in entries.items():
            kind, _, slug = record["source"].partition(":")
            if kind == "bootstrap":
                source = (args.source / f"{slug}.svg").read_text(encoding="utf-8")
                outputs[icons / f"{icon_id}.svg"] = normalize(source).encode()
            elif kind == "customized-bootstrap":
                for base in [slug, *record.get("sources", [])]:
                    if not (args.source / f"{base}.svg").is_file():
                        raise ValueError(f"{icon_id}: missing upstream source {base}")
        down = ROOT / icon_asset("chevron.down", entries)
        source = outputs[down].decode("utf-8") if down in outputs else down.read_text(encoding="utf-8")
        for suffix, color in (("", "#e0e0e0"), ("-light", "#2b2b2b"), ("-disabled", "#808080")):
            path = ROOT / f"assets/ui/select-chevron{suffix}.svg"
            outputs[path] = source.replace("currentColor", color).encode()
        qrc = ROOT / "assets/pictura.qrc"
        outputs[qrc] = resource_manifest(qrc.read_text(encoding="utf-8"), entries).encode()
        outputs[ROOT / "docs/dev/icon-provenance.md"] = provenance_markdown(artwork).encode()
        for site_file in sorted((ROOT / "site/icons").glob("*.svg")):
            desktop_file = ROOT / icon_asset(site_file.stem, entries)
            outputs[site_file] = (
                outputs[desktop_file] if desktop_file in outputs else desktop_file.read_bytes()
            )
        changed = drift(outputs)
    except (OSError, KeyError, ValueError, ET.ParseError) as error:
        print(f"sync-bootstrap-icons: {error}", file=sys.stderr)
        return 1
    for path in changed:
        if args.check:
            print(f"drift: {path.relative_to(ROOT)}", file=sys.stderr)
        else:
            path.write_bytes(outputs[path])
    print(f"sync-bootstrap-icons: {len(outputs)} generated files, {len(changed)} changed")
    return int(args.check and bool(changed))


if __name__ == "__main__":
    sys.exit(main())
