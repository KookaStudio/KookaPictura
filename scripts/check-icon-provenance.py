#!/usr/bin/env python3
"""Verify the bundled icon inventory, artwork, and attribution."""
from __future__ import annotations

import argparse
from collections import Counter
import json
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
SVG_NS = "{http://www.w3.org/2000/svg}"
ELEMENTS = {
    "svg", "g", "path", "circle", "ellipse", "rect", "line", "polygon", "polyline",
    "defs", "linearGradient", "radialGradient", "stop",
}
ATTRIBUTES = {
    "viewBox", "fill", "fill-rule", "fill-opacity", "opacity", "transform",
    "stroke", "stroke-width", "stroke-linecap", "stroke-linejoin",
    "stroke-opacity", "stroke-dasharray", "stroke-dashoffset", "d", "points",
    "cx", "cy", "r", "rx", "ry", "x", "y", "x1", "x2", "y1", "y2", "width", "height",
    "id", "offset", "stop-color", "stop-opacity",
}
SOURCE = re.compile(r"(?:customized-)?bootstrap:[a-z0-9]+(?:-[a-z0-9]+)*")


def self_check() -> None:
    stock = (
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none">'
        '<g fill="currentColor" transform="scale(1.5)"><path d="M1 1h14v14H1z"/></g></svg>'
    )
    assert not svg_errors(stock)
    stroke = stock.replace(
        'fill="currentColor"', 'stroke="currentColor" stroke-width="1" '
        'stroke-linecap="round" stroke-linejoin="round"',
    )
    assert not svg_errors(stroke)
    gradient = (
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none">'
        '<defs><linearGradient id="tone"><stop offset="0" stop-color="currentColor" '
        'stop-opacity=".3"/><stop offset="1" stop-color="currentColor"/></linearGradient></defs>'
        '<path fill="url(#tone)" d="M2 2h20v20H2z"/></svg>'
    )
    assert not svg_errors(gradient)
    for bad in (
        stock.replace("24 24", "16 16"), stock.replace("viewBox", 'width="24" viewBox'),
        stock.replace("currentColor", "#fff"), stock.replace("<path", "<text"),
        stock.replace("<path", '<image href="https://example.test/a.png"'),
        stock.replace("<path", '<path onload="anything()"'),
        stroke.replace('stroke-width="1"', 'stroke-width="2"'),
        stroke.replace('stroke-linecap="round"', 'stroke-linecap="butt"'),
        gradient.replace("url(#tone)", "url(#missing)"),
        gradient.replace("url(#tone)", "url(https://example.test/a.svg#tone)"),
        gradient.replace('stop-color="currentColor"', 'stop-color="#fff"'),
    ):
        assert svg_errors(bad), bad
    records = {"tool.fixture": {"source": "bootstrap:brush-fill"}}
    assert not inventory_errors(records, set(records), list(records))
    for disk, resources in ((set(), list(records)), (set(records), []),
                            (set(records), list(records) * 2),
                            (set(records) | {"orphan"}, list(records)),
                            (set(records), [*records, "orphan"])):
        assert inventory_errors(records, disk, resources)
    assert inventory_errors({"tool.fixture": {"source": "bootstrap:"}}, set(records), list(records))
    try:
        json.loads('{"tool.fixture": 1, "tool.fixture": 2}', object_pairs_hook=unique_object)
    except ValueError:
        pass
    else:
        raise AssertionError("duplicate IDs must fail")
    from tempfile import TemporaryDirectory

    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        paths = {
            "LICENSES/Bootstrap-Icons-MIT.txt": "The MIT License\nThe Bootstrap Authors\n",
            "LICENSES/Lucide.txt": "ISC License\nMIT License\n",
            "NOTICE.md": "Bootstrap Icons\nLucide\n",
            "THIRD-PARTY-LICENSES": "Bootstrap Icons\nLucide\n",
            "site/icons/LICENSE.txt": "The MIT License\nThe Bootstrap Authors\n",
            "site/index.html": '<i style="mask-image:url(./icons/tool.fixture.svg)"></i>',
            "site/icons/tool.fixture.svg": stock,
            "assets/icons/tool.fixture.svg": stock,
            "assets/icons/lucide-map.json": '{"entries":{"tool.fixture":{}}}',
            "assets/icon-comparison/lucide.json": '{"entries":{"tool.fixture":"<svg/>"}}',
        }
        for address, content in paths.items():
            path = root / address
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(content, encoding="utf-8")
        assert not attribution_errors(root)
        assert not website_errors(root)
        (root / "site/icons/tool.fixture.svg").write_text("stale", encoding="utf-8")
        assert website_errors(root) == ["website icon differs from desktop: tool.fixture.svg"]
        (root / "site/icons/tool.fixture.svg").unlink()
        assert website_errors(root) == ["website icon URL is missing: tool.fixture.svg"]
        (root / "site/icons/LICENSE.txt").unlink()
        assert attribution_errors(root)


def unique_object(items: list[tuple]) -> dict:
    result = {}
    for key, value in items:
        if key in result:
            raise ValueError(f"duplicate JSON key: {key}")
        result[key] = value
    return result


def inventory_errors(entries: dict, files: set[str], resources: list[str]) -> list[str]:
    errors = []
    for label, recorded in (("disk", files), ("Qt manifest", set(resources))):
        errors.extend(f"{label} icon with no map entry: {icon_id}"
                      for icon_id in sorted(recorded - entries.keys()))
        errors.extend(f"map icon missing from {label}: {icon_id}"
                      for icon_id in sorted(entries.keys() - recorded))
    errors.extend(f"duplicate icon in Qt manifest: {icon_id}"
                  for icon_id, count in sorted(Counter(resources).items()) if count > 1)
    for icon_id, record in sorted(entries.items()):
        source = record.get("source", "") if isinstance(record, dict) else ""
        if not isinstance(source, str) or (source != "original" and not SOURCE.fullmatch(source)):
            errors.append(f"{icon_id}: invalid Bootstrap provenance {source!r}")
    return errors


def svg_errors(xml: str) -> list[str]:
    try:
        root = ET.fromstring(xml)
    except ET.ParseError as error:
        return [f"invalid SVG: {error}"]
    if root.tag != f"{SVG_NS}svg" or root.get("viewBox") != "0 0 24 24":
        return ["expected the 24-unit SVG root"]
    errors = []
    if "width" in root.attrib or "height" in root.attrib or root.get("fill") != "none":
        errors.append('SVG root must be dimensionless and use fill="none"')
    local_gradients = {
        f"url(#{identifier})"
        for definitions in root.findall(f"{SVG_NS}defs")
        for gradient in definitions
        if gradient.tag in {f"{SVG_NS}linearGradient", f"{SVG_NS}radialGradient"}
        if (identifier := gradient.get("id")) and re.fullmatch(r"[a-z][a-z0-9-]*", identifier)
    }

    def check_element(element, stroke, scale):
        if element.tag not in {f"{SVG_NS}{name}" for name in ELEMENTS}:
            errors.append(f"unsupported element: {element.tag.rsplit('}', 1)[-1]}")
        if ((element.text or "").strip() or (element.tail or "").strip()
                or set(element.attrib) - ATTRIBUTES):
            errors.append("unsupported SVG text or attribute")
        if element.get("fill", "none") not in {"none", "currentColor"} | local_gradients:
            errors.append("fill must be none, currentColor, or a local alpha gradient")
        if element.get("stroke", "none") not in {"none", "currentColor"}:
            errors.append("stroke must be none or currentColor")
        if element.tag == f"{SVG_NS}stop" and element.get("stop-color") != "currentColor":
            errors.append("gradient stops must use currentColor")
        transform = element.get("transform", "")
        for factor in re.findall(r"scale\(\s*([0-9.]+)\s*\)", transform):
            scale *= float(factor)
        local = stroke | {key: value for key, value in element.attrib.items()
                          if key.startswith("stroke")}
        if len(element) == 0 and local.get("stroke") == "currentColor":
            width = float(local.get("stroke-width", "1")) * scale
            if (not 1.5 <= width <= 2 or local.get("stroke-linecap") != "round"
                    or local.get("stroke-linejoin") != "round"):
                errors.append("visible strokes must be 1.5–2 units with round caps and joins")
        for child in element:
            check_element(child, local, scale)

    try:
        check_element(root, {}, 1.0)
    except ValueError:
        errors.append("invalid SVG stroke width or scale")
    if len(root) == 0:
        errors.append("SVG contains no drawing")
    return errors


def attribution_errors(root: Path) -> list[str]:
    errors = []
    for address, phrases in {
        "LICENSES/Bootstrap-Icons-MIT.txt": ("The MIT License", "The Bootstrap Authors"),
        "LICENSES/Lucide.txt": ("ISC", "MIT"),
        "NOTICE.md": ("Bootstrap Icons", "Lucide"),
        "THIRD-PARTY-LICENSES": ("Bootstrap Icons", "Lucide"),
    }.items():
        file = root / address
        if not file.is_file() or any(
            phrase not in file.read_text(encoding="utf-8") for phrase in phrases
        ):
            errors.append(f"missing attribution in {address}")
    license_path = root / "LICENSES/Bootstrap-Icons-MIT.txt"
    site_license = root / "site/icons/LICENSE.txt"
    if (not site_license.is_file() or not license_path.is_file()
            or site_license.read_bytes() != license_path.read_bytes()):
        errors.append("website Bootstrap MIT text is missing or differs")
    legacy_map = root / "assets/icons/lucide-map.json"
    legacy_art = root / "assets/icon-comparison/lucide.json"
    if not legacy_map.is_file() or not legacy_art.is_file():
        errors.append("legacy comparison database or map is missing")
    elif set(json.loads(legacy_map.read_text(encoding="utf-8"))["entries"]) != set(
        json.loads(legacy_art.read_text(encoding="utf-8"))["entries"]
    ):
        errors.append("legacy comparison database disagrees with the historical map")
    return errors


def website_errors(root: Path) -> list[str]:
    site = root / "site"
    errors = []
    referenced = set(re.findall(
        r"\./icons/([\w.-]+\.svg)", (site / "index.html").read_text(encoding="utf-8")
    ))
    for name in sorted(referenced):
        if not (site / "icons" / name).is_file():
            errors.append(f"website icon URL is missing: {name}")
    for file in sorted((site / "icons").glob("*.svg")):
        desktop = root / "assets/icons" / file.name
        if not desktop.is_file() or file.read_bytes() != desktop.read_bytes():
            errors.append(f"website icon differs from desktop: {file.name}")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        self_check()
        print("icon provenance: self-check OK")
        return 0
    icons = ROOT / "assets/icons"
    try:
        doc = json.loads((icons / "bootstrap-map.json").read_text(encoding="utf-8"),
                         object_pairs_hook=unique_object)
        files = {path.stem: path for path in icons.glob("*.svg")}
        qrc = ET.parse(ROOT / "assets/pictura.qrc")
        resources = [Path(file.text).stem for block in qrc.findall("qresource")
                     if block.get("prefix") == "/" for file in block.findall("file")
                     if file.text and file.text.startswith("icons/") and file.text.endswith(".svg")]
        errors = inventory_errors(doc["entries"], set(files), resources)
        pin = doc["bootstrap"]
        if not re.fullmatch(r"[a-f0-9]{40}", pin["commit"]) or not pin["version"]:
            errors.append("Bootstrap source must specify a version and commit")
        for icon_id, path in sorted(files.items()):
            errors.extend(f"{icon_id}: {error}"
                          for error in svg_errors(path.read_text(encoding="utf-8")))
        errors.extend(attribution_errors(ROOT))
        errors.extend(website_errors(ROOT))
    except (OSError, KeyError, ValueError, ET.ParseError) as error:
        errors = [str(error)]
    if errors:
        print("icon provenance: FAILED", file=sys.stderr)
        for error in errors:
            print(f"  {error}", file=sys.stderr)
        return 1
    print(f"icon provenance: OK ({len(files)} bundled SVGs)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
