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

from icon_catalog import APP_MAP, ICON_DIR, SOL_CATALOG, catalog_id, icon_asset, resource_icons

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
PRESERVE_PAINT = "data-pictura-preserve-paint"
FIXED_PAINT = {"tool.pathselection": ("fill", "#000000"), "tab.close": ("stroke", "#dc2a2a")}

SOURCE = re.compile(r"(?:(?:customized-)?bootstrap|simple-icons):[a-z0-9]+(?:-[a-z0-9]+)*")


def self_check() -> None:
    stock = (
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none">'
        '<g fill="currentColor" transform="scale(1.5)"><path d="M1 1h14v14H1z"/></g></svg>'
    )
    assert not svg_errors(stock)
    tool = stock.replace('viewBox="0 0 24 24"', 'viewBox="0 0 24 20"')
    assert not svg_errors(tool, "tool.fixture")
    accent = tool.replace('fill="none"', f'fill="none" {PRESERVE_PAINT}="true"', 1)
    accent = accent.replace('fill="currentColor"', 'fill="#000000"')
    assert not svg_errors(accent, "tool.pathselection")
    assert svg_errors(accent, "tool.fixture")
    assert svg_errors(accent.replace('#000000', '#101010'), "tool.pathselection")
    red = stock.replace('fill="none"', f'fill="none" {PRESERVE_PAINT}="true"', 1)
    red = red.replace('fill="currentColor"', 'stroke="#dc2a2a"')
    assert not svg_errors(red, "tab.close")
    assert svg_errors(red, "file.close")
    assert svg_errors(stock, "tool.fixture")
    assert svg_errors(tool, "layers.fixture")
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
    fixture = [("tool.fixture", "icons/tool.fixture.svg")]
    assert not inventory_errors(records, set(records), fixture)
    for disk, resources in ((set(), fixture), (set(records), []),
                            (set(records), fixture * 2),
                            (set(records) | {"orphan"}, fixture),
                            (set(records), [*fixture, ("orphan", "icons/orphan.svg")])):
        assert inventory_errors(records, disk, resources)
    assert inventory_errors({"tool.fixture": {"source": "bootstrap:"}}, set(records), fixture)
    shared = {
        "actions.plus": {"source": "original", "glyph": "plus"},
        "layers.plus": {"source": "original", "glyph": "plus", "asset": "actions.plus"},
    }
    aliases = [(name, "icons/actions.plus.svg") for name in shared]
    assert not inventory_errors(shared, {"actions.plus"}, aliases, {"plus"})
    shared_tool = {"actions.plus": shared["actions.plus"], "tool.plus": shared["layers.plus"]}
    tool_aliases = [("actions.plus", "icons/actions.plus.svg"), ("tool.plus", "icons/actions.plus.svg")]
    assert inventory_errors(shared_tool, {"actions.plus"}, tool_aliases, {"plus"}) == [
        "tool.plus: shared asset must use the same canvas size",
    ]
    assert inventory_errors(shared, {"actions.plus"}, aliases)
    assert inventory_errors(
        shared, {"actions.plus"}, [aliases[0], ("layers.plus", "icons/layers.plus.svg")], {"plus"}
    )
    assert not catalog_svg_errors("plus", stock)
    assert catalog_svg_errors("f0001", stock)
    assert catalog_svg_errors("cr_eyedropper", stock)
    assert catalog_svg_errors("plus", stock.replace("<path", '<image href="https://example.test/a.png"'))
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
            "LICENSES/Kooka-Pictura-Icons-MIT.txt": "The MIT License\nKooka Pictura contributors\n",
            "LICENSES/Lucide.txt": "ISC License\nMIT License\n",
            "NOTICE.md": "Kooka Pictura artwork under MIT\nLucide\nSimple Icons CC0-1.0\n",
            "THIRD-PARTY-LICENSES": "Kooka Pictura artwork under MIT\nLucide\nSimple Icons CC0-1.0\n",
            "site/icons/LICENSE.txt": "The MIT License\nKooka Pictura contributors\n",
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
        brands = {"tool.fixture": {"source": "simple-icons:github", "license": "CC0-1.0"}}
        assert not inventory_errors(brands, set(brands), fixture)
        assert inventory_errors(
            {"tool.fixture": {"source": "simple-icons:github"}}, set(brands), fixture
        )
        assert not attribution_errors(root, brands)
        assert attribution_errors(root, records)
        assert not website_errors(root, brands)
        (root / "site/icons/tool.fixture.svg").write_text("stale", encoding="utf-8")
        assert website_errors(root, brands) == ["website icon differs from desktop: tool.fixture.svg"]
        (root / "site/icons/tool.fixture.svg").unlink()
        assert website_errors(root, brands) == ["website icon URL is missing: tool.fixture.svg"]
        (root / "site/icons/LICENSE.txt").unlink()
        assert attribution_errors(root, brands)


def unique_object(items: list[tuple]) -> dict:
    result = {}
    for key, value in items:
        if key in result:
            raise ValueError(f"duplicate JSON key: {key}")
        result[key] = value
    return result


def inventory_errors(entries: dict, files: set[str], resources: list[tuple[str, str]],
                     glyphs: set[str] | frozenset[str] = frozenset()) -> list[str]:
    errors = []
    ids = [icon_id for icon_id, _ in resources]
    errors.extend(f"Qt manifest icon with no map entry: {icon_id}"
                  for icon_id in sorted(set(ids) - entries.keys()))
    errors.extend(f"map icon missing from Qt manifest: {icon_id}"
                  for icon_id in sorted(entries.keys() - set(ids)))
    errors.extend(f"duplicate icon in Qt manifest: {icon_id}"
                  for icon_id, count in sorted(Counter(ids).items()) if count > 1)
    assets = {}
    for icon_id, record in sorted(entries.items()):
        source = record.get("source", "") if isinstance(record, dict) else ""
        if not isinstance(source, str) or (source != "original" and not SOURCE.fullmatch(source)):
            errors.append(f"{icon_id}: invalid icon provenance {source!r}")
        elif source.startswith("simple-icons:") and record.get("license") != "CC0-1.0":
            errors.append(f"{icon_id}: missing Simple Icons CC0-1.0 provenance")
        try:
            asset = icon_asset(icon_id, entries)
        except ValueError as error:
            errors.append(str(error))
            continue
        assets[icon_id] = asset
        glyph = record.get("glyph")
        if glyph is not None and (not isinstance(glyph, str) or not catalog_id(glyph) or glyph not in glyphs):
            errors.append(f"{icon_id}: unknown Sol catalog glyph {glyph!r}")
        if "asset" in record:
            canonical = entries.get(asset.stem)
            if render_viewbox(icon_id) != render_viewbox(asset.stem):
                errors.append(f"{icon_id}: shared asset must use the same canvas size")
            if (not isinstance(canonical, dict) or "asset" in canonical
                    or not glyph or canonical.get("glyph") != glyph):
                errors.append(f"{icon_id}: shared asset must name a direct binding of the same Sol glyph")
    expected_files = {asset.stem for asset in assets.values()}
    errors.extend(f"disk icon with no map binding: {name}" for name in sorted(files - expected_files))
    errors.extend(f"render asset missing from disk: {name}" for name in sorted(expected_files - files))
    for icon_id, source in resources:
        if icon_id in assets and assets[icon_id].relative_to("assets").as_posix() != source:
            errors.append(f"{icon_id}: Qt source differs from its app mapping")
    return errors


def catalog_svg_errors(name: str, xml: str) -> list[str]:
    if not catalog_id(name):
        return ["expected a named non-cursor Sol glyph"]
    try:
        root = ET.fromstring(xml)
    except ET.ParseError as error:
        return [f"invalid SVG: {error}"]
    if root.tag != f"{SVG_NS}svg" or root.get("viewBox", "").split() != ["0", "0", "24", "24"]:
        return ["expected the 24-unit SVG root"]
    errors = []
    for element in root.iter():
        tag = element.tag.rsplit("}", 1)[-1]
        if tag in {"image", "feImage", "script", "foreignObject", "text", "style"}:
            errors.append(f"unsupported catalog element: {tag}")
        for key, value in element.attrib.items():
            attribute = key.rsplit("}", 1)[-1]
            urls = re.findall(r"url\(([^)]*)\)", value, re.IGNORECASE)
            if (attribute.lower().startswith("on")
                    or (attribute == "href" and not value.startswith("#"))
                    or any(not url.strip(" \"'").startswith("#") for url in urls)):
                errors.append(f"external resource or event attribute: {attribute}")
    return errors


def render_viewbox(icon_id: str) -> str:
    return "0 0 24 20" if icon_id.startswith("tool.") else "0 0 24 24"


def svg_errors(xml: str, icon_id: str = "") -> list[str]:
    try:
        root = ET.fromstring(xml)
    except ET.ParseError as error:
        return [f"invalid SVG: {error}"]
    viewbox = render_viewbox(icon_id)
    if root.tag != f"{SVG_NS}svg" or root.get("viewBox") != viewbox:
        return [f"expected SVG root with viewBox=\"{viewbox}\""]
    errors = []
    if "width" in root.attrib or "height" in root.attrib or root.get("fill") != "none":
        errors.append('SVG root must be dimensionless and use fill="none"')
    fixed_paint = FIXED_PAINT.get(icon_id) if root.get(PRESERVE_PAINT) == "true" else None
    if PRESERVE_PAINT in root.attrib and fixed_paint is None:
        errors.append("unexpected fixed SVG paint marker")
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
        unsupported = set(element.attrib) - ATTRIBUTES
        if element is root:
            unsupported.discard(PRESERVE_PAINT)
        if (element.text or "").strip() or (element.tail or "").strip() or unsupported:
            errors.append("unsupported SVG text or attribute")
        fill = element.get("fill", "none")
        if fill not in {"none", "currentColor"} | local_gradients and ("fill", fill) != fixed_paint:
            errors.append("unapproved SVG fill")
        color = element.get("stroke", "none")
        if color not in {"none", "currentColor"} and ("stroke", color) != fixed_paint:
            errors.append("unapproved SVG stroke color")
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


def attribution_errors(root: Path, entries: dict) -> list[str]:
    errors = []
    notices = {
        "LICENSES/Kooka-Pictura-Icons-MIT.txt": ("The MIT License", "Kooka Pictura contributors"),
        "LICENSES/Lucide.txt": ("ISC", "MIT"),
        "NOTICE.md": ("Kooka Pictura", "MIT", "Lucide"),
        "THIRD-PARTY-LICENSES": ("Kooka Pictura", "MIT", "Lucide"),
    }
    if any(isinstance(entry, dict) and str(entry.get("source", "")).startswith("simple-icons:")
           for entry in entries.values()):
        for address in ("NOTICE.md", "THIRD-PARTY-LICENSES"):
            notices[address] += ("Simple Icons", "CC0-1.0")
    bootstrap_license = root / "LICENSES/Bootstrap-Icons-MIT.txt"
    bootstrap_ids = {
        icon_id for icon_id, entry in entries.items()
        if isinstance(entry, dict) and isinstance(entry.get("source"), str)
        and entry["source"].startswith(("bootstrap:", "customized-bootstrap:"))
    }
    if bootstrap_ids:
        notices["LICENSES/Bootstrap-Icons-MIT.txt"] = ("The MIT License", "The Bootstrap Authors")
        for address in ("NOTICE.md", "THIRD-PARTY-LICENSES"):
            notices[address] += ("Bootstrap Icons",)
    if any(path.stem in bootstrap_ids for path in (root / "site/icons").glob("*.svg")):
        site_bootstrap = root / "site/icons/Bootstrap-Icons-MIT.txt"
        if (not site_bootstrap.is_file() or not bootstrap_license.is_file()
                or site_bootstrap.read_bytes() != bootstrap_license.read_bytes()):
            errors.append("website Bootstrap MIT text is missing or differs")
    for address, phrases in notices.items():
        file = root / address
        if not file.is_file() or any(
            phrase not in file.read_text(encoding="utf-8") for phrase in phrases
        ):
            errors.append(f"missing attribution in {address}")
    license_path = root / "LICENSES/Kooka-Pictura-Icons-MIT.txt"
    site_license = root / "site/icons/LICENSE.txt"
    if (not site_license.is_file() or not license_path.is_file()
            or site_license.read_bytes() != license_path.read_bytes()):
        errors.append("website project MIT text is missing or differs")
    legacy_map = root / "assets/icons/lucide-map.json"
    legacy_art = root / "assets/icon-comparison/lucide.json"
    if not legacy_map.is_file() or not legacy_art.is_file():
        errors.append("legacy comparison database or map is missing")
    elif set(json.loads(legacy_map.read_text(encoding="utf-8"))["entries"]) != set(
        json.loads(legacy_art.read_text(encoding="utf-8"))["entries"]
    ):
        errors.append("legacy comparison database disagrees with the historical map")
    return errors


def website_errors(root: Path, entries: dict) -> list[str]:
    site = root / "site"
    errors = []
    referenced = set(re.findall(
        r"\./icons/([\w.-]+\.svg)", (site / "index.html").read_text(encoding="utf-8")
    ))
    for name in sorted(referenced):
        if not (site / "icons" / name).is_file():
            errors.append(f"website icon URL is missing: {name}")
    for file in sorted((site / "icons").glob("*.svg")):
        if file.stem not in entries:
            errors.append(f"website icon has no app mapping: {file.name}")
            continue
        desktop = root / icon_asset(file.stem, entries)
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
    icons = ROOT / ICON_DIR
    try:
        doc = json.loads((ROOT / APP_MAP).read_text(encoding="utf-8"),
                         object_pairs_hook=unique_object)
        files = {path.stem: path for path in icons.glob("*.svg")}
        qrc = ET.parse(ROOT / "assets/pictura.qrc")
        resources = resource_icons(qrc.getroot())
        catalog = {path.stem: path for path in (ROOT / SOL_CATALOG).glob("*.svg")}
        errors = inventory_errors(doc["entries"], set(files), resources, set(catalog))
        if any((file.text or "").startswith("icon-library/") for file in qrc.iter("file")):
            errors.append("Sol source catalog entries must not be bundled as Qt resources")
        pin = doc["bootstrap"]
        if not re.fullmatch(r"[a-f0-9]{40}", pin["commit"]) or not pin["version"]:
            errors.append("Bootstrap source must specify a version and commit")
        for icon_id, path in sorted(files.items()):
            errors.extend(f"{icon_id}: {error}"
                          for error in svg_errors(path.read_text(encoding="utf-8"), icon_id))
        for glyph, path in sorted(catalog.items()):
            errors.extend(f"catalog {glyph}: {error}"
                          for error in catalog_svg_errors(glyph, path.read_text(encoding="utf-8")))
        errors.extend(attribution_errors(ROOT, doc["entries"]))
        errors.extend(website_errors(ROOT, doc["entries"]))
    except (OSError, KeyError, ValueError, ET.ParseError) as error:
        errors = [str(error)]
    if errors:
        print("icon provenance: FAILED", file=sys.stderr)
        for error in errors:
            print(f"  {error}", file=sys.stderr)
        return 1
    print(f"icon provenance: OK ({len(resources)} app IDs, {len(files)} render SVGs)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
