#!/usr/bin/env python3
"""Verify the bundled icon inventory, artwork, and attribution."""
from __future__ import annotations

import argparse
from base64 import b64decode
from html.parser import HTMLParser
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory
import xml.etree.ElementTree as ET

from light_icons import light_master, light_paths
from icon_catalog import APP_MAP, catalog_id, icon_asset, icon_relative_path, load_map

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


CURSOR_NAME = re.compile(r"[a-z0-9][a-z0-9._-]*\.svg")
APP_ID = re.compile(r"[a-zA-Z0-9][a-zA-Z0-9._-]*")
NOTICE_FILES = ("NOTICE.md", "THIRD-PARTY-LICENSES", "LICENSES/Kooka-Pictura-Icons-MIT.txt")
ICON_INVENTORY = Path("crates/pictura-app/cpp/tests/icon_inventory.h")


def existing_icon_ids(root: Path) -> set[str]:
    inventory = (root / ICON_INVENTORY).read_text(encoding="utf-8")
    ids = set()
    for name in ("existingSvgIconIds", "existingStylesheetSvgIds"):
        match = re.search(rf"\b{name}\[\]\s*=\s*\{{([^}}]*)\}};", inventory, re.S)
        if not match:
            raise ValueError(f"{ICON_INVENTORY}: missing {name} inventory")
        ids.update(re.findall(r'"(' + APP_ID.pattern + r')"', match[1]))
    return ids


def inventory_errors(root: Path, manifest: dict, required_ids: set[str]) -> list[str]:
    bindings = manifest["bindings"]
    glyphs = manifest["glyphs"]
    catalog = {path.stem for path in (root / "icon-library/glyphs").glob("*.svg")}
    expected = set()
    errors = [f"missing icon binding: {name}" for name in sorted(required_ids - bindings.keys())]

    for name in sorted(catalog - glyphs.keys()):
        errors.append(f"missing catalog glyph: {name}")
    for id, metadata in glyphs.items():
        relative = icon_relative_path(metadata["path"])
        expected.add(relative)
        source = metadata.get("source")
        license = metadata.get("license")
        tags = metadata.get("tags")
        valid_provenance = ((source in ("sol-study", "original") and license == "MIT")
                            or (source in ("simple-icons:discord", "simple-icons:github")
                                and license == "CC0-1.0"))
        if (not catalog_id(id) or not valid_provenance
                or not isinstance(metadata.get("description"), str) or not metadata["description"].strip()
                or not isinstance(tags, list) or not tags
                or any(not isinstance(tag, str) or not tag.strip() for tag in tags)):
            errors.append(f"invalid glyph metadata: {id}")
        if id in catalog and relative != Path(f"icon-library/glyphs/{id}.svg"):
            errors.append(f"catalog glyph path differs from its ID: {id}")
        if not (root / relative).is_file():
            errors.append(f"missing glyph file: {relative}")
        elif relative.parts[0] == "icon-library":
            errors.extend(f"{id}: {error}" for error in
                          catalog_svg_errors(id, (root / relative).read_text(encoding="utf-8")))

    for id, binding in bindings.items():
        relative = icon_relative_path(binding["asset"])
        expected.add(relative)
        if not APP_ID.fullmatch(id) or binding.get("glyph") not in glyphs:
            errors.append(f"invalid icon binding: {id}")
        if not (root / relative).is_file():
            errors.append(f"missing render file for {id}: {relative}")
            continue
        xml = (root / relative).read_text(encoding="utf-8")
        if id.startswith("ui."):
            svg = ET.fromstring(xml)
            if svg.tag != f"{SVG_NS}svg" or svg.get("viewBox") != "0 0 24 24":
                errors.append(f"invalid stylesheet SVG: {id}")
        else:
            errors.extend(f"{id}: {error}" for error in svg_errors(xml, id))

    for directory in ("icons", "ui", "icon-library/glyphs"):
        for path in (root / directory).glob("*.svg"):
            if path.relative_to(root) not in expected:
                errors.append(f"orphaned SVG: {path.relative_to(root)}")
    return errors


def cursor_errors(root: Path, manifest: dict) -> list[str]:
    files = {path.name for path in (root / "cursors/glyphs").glob("*.svg")}
    expected = set(manifest["glyphs"])
    errors = [f"cursor inventory differs: {name}" for name in sorted(files ^ expected)]
    for id, binding in manifest["bindings"].items():
        if not APP_ID.fullmatch(id) or binding.get("glyph") not in expected:
            errors.append(f"invalid cursor binding: {id}")
    for name, metadata in manifest["glyphs"].items():
        if (not CURSOR_NAME.fullmatch(name) or not metadata.get("description")
                or not metadata.get("tags")):
            errors.append(f"invalid cursor metadata: {name}")
        if name in files:
            svg = ET.parse(root / "cursors/glyphs" / name).getroot()
            if svg.tag != f"{SVG_NS}svg" or svg.get("viewBox") != "0 0 32 32":
                errors.append(f"invalid cursor canvas: {name}")
    return errors


def website_errors(root: Path, entries: dict) -> list[str]:
    site = root / "site"
    referenced = set(re.findall(
        r"\./icons/([\w.-]+\.svg)", (site / "index.html").read_text(encoding="utf-8")
    ))
    errors = [f"website icon URL is missing: {name}" for name in sorted(referenced)
              if not (site / "icons" / name).is_file()]
    for file in sorted((site / "icons").glob("*.svg")):
        if file.stem not in entries:
            errors.append(f"website icon has no app mapping: {file.name}")
            continue
        desktop = root / icon_asset(file.stem, entries)
        if not desktop.is_file() or file.read_bytes() != desktop.read_bytes():
            errors.append(f"website icon differs from desktop: {file.name}")
    return errors


class ReviewLinks(HTMLParser):
    def __init__(self):
        super().__init__()
        self.urls = []

    def handle_starttag(self, tag, attrs):
        self.urls.extend(value for key, value in attrs if key in ("href", "src") and value)


def check_review_artifacts(root: Path, manifest: dict) -> list[str]:
    current = set()
    for asset in {binding["asset"] for binding in manifest["bindings"].values()}:
        text = (root / "assets" / asset).read_text(encoding="utf-8")
        text = re.sub(r"^\s*(?:(?:<!--.*?-->|<\?xml.*?\?>)\s*)+", "", text, flags=re.S)
        if 'data-pictura-preserve-paint="true"' in text:
            current.update(text.replace("currentColor", color).encode() for color in ("#fff", "#2b2b2b"))
        else:
            current.add(text.encode())

    errors = []
    catalog_files = {"assets/" + data["path"] for data in manifest["glyphs"].values()}
    catalog_files.update("assets/light/" + path.as_posix() for path in light_paths(manifest))
    previews = set()
    for page in ("icon-review.html", "sol-icon-catalog.html"):
        document = (root / page).read_text(encoding="utf-8")
        links = ReviewLinks()
        links.feed(document)
        for url in links.urls:
            path = url.split("#", 1)[0]
            if path not in {"icon-review.html", "sol-icon-catalog.html",
                            "LICENSES/Kooka-Pictura-Icons-MIT.txt"} | catalog_files:
                errors.append(f"{page}: unexpected review link: {url}")
        for mime, blob in re.findall(r"data:([^;,]+);base64,([A-Za-z0-9+/=]+)", document):
            if mime == "image/svg+xml" and (decoded := b64decode(blob, validate=True)) in current:
                previews.add(decoded)
            else:
                errors.append(f"{page}: embedded artwork differs from current SVGs")
    if previews != current:
        errors.append("current icon previews are missing from the tracked review")
    return errors


def check_source_tree(root: Path) -> list[str]:
    artwork = root / "assets"
    icons = load_map(root / APP_MAP)
    cursors = load_map(artwork / "cursors/map.json")
    errors = inventory_errors(artwork, icons, existing_icon_ids(root))
    expected = light_paths(icons)
    actual = {file.relative_to(artwork / "light") for file in (artwork / "light").rglob("*.svg")}
    for path in sorted(actual ^ expected):
        errors.append(f"light artwork inventory differs: {path}")
    for path in sorted(actual & expected):
        if (artwork / "light" / path).read_bytes() != light_master(artwork, path):
            errors.append(f"stale light artwork: {path}")
    errors += cursor_errors(artwork, cursors)
    errors += check_review_artifacts(root, icons)
    errors += website_errors(root, icons["bindings"])
    for notice in NOTICE_FILES[:2]:
        body = (root / notice).read_text(encoding="utf-8")
        if not all(token in body for token in ("MIT", "Simple Icons", "CC0-1.0")):
            errors.append(f"missing artwork attribution in {notice}")
    license = root / NOTICE_FILES[-1]
    if license.read_bytes() != (root / "site/icons/LICENSE.txt").read_bytes():
        errors.append("site artwork license differs from the project license")
    return errors


def check_staged_package(root: Path, staged: Path) -> list[str]:
    source = root / "assets"
    icons = load_map(source / "icons/app-map.json")
    cursors = load_map(source / "cursors/map.json")
    files = {
        Path("icons/app-map.json"), Path("cursors/map.json"),
        *(icon_relative_path(item["path"]) for item in icons["glyphs"].values()),
        *(icon_relative_path(item["asset"]) for item in icons["bindings"].values()),
        *(Path("cursors/glyphs") / key for key in cursors["glyphs"]),
    }
    files.update(Path("light") / path for path in light_paths(icons))
    expected = {relative: source / relative for relative in files}
    expected.update({Path("notices") / Path(name).name: root / name for name in NOTICE_FILES})
    actual = {p.relative_to(staged) for p in staged.rglob("*") if p.is_file()}
    errors = [f"missing staged artwork: {name}" for name in sorted(expected.keys() - actual)]
    errors += [f"unexpected staged artwork: {name}" for name in sorted(actual - expected.keys())]
    for path in sorted(actual & expected.keys()):
        if (staged / path).read_bytes() != expected[path].read_bytes():
            errors.append(f"staged artwork differs: {path}")
    return errors


def self_check() -> None:
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none">'
           '<path fill="currentColor" d="M1 1h14v14H1z"/></svg>')
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        asset = root / "icons/fixture.svg"
        asset.parent.mkdir()
        asset.write_text(svg, encoding="utf-8")
        inventory = root / ICON_INVENTORY
        inventory.parent.mkdir(parents=True)
        inventory.write_text(
            'inline constexpr const char* existingSvgIconIds[] = {"fixture", "fixture.alias"};\n'
            'inline constexpr const char* existingStylesheetSvgIds[] = {"ui.fixture"};\n',
            encoding="utf-8",
        )
        required_ids = existing_icon_ids(root)
        assert required_ids == {"fixture", "fixture.alias", "ui.fixture"}
        binding = {"asset": "icons/fixture.svg", "glyph": "fixture"}
        manifest = {
            "bindings": {id: binding for id in required_ids},
            "glyphs": {"fixture": {"path": "icons/fixture.svg", "description": "Fixture",
                                   "tags": ["test"], "source": "original", "license": "MIT"}},
        }
        assert not inventory_errors(root, manifest, required_ids)
        del manifest["bindings"]["fixture.alias"]
        assert inventory_errors(root, manifest, required_ids) == ["missing icon binding: fixture.alias"]
        manifest["bindings"]["fixture.alias"] = binding
        asset.unlink()
        assert inventory_errors(root, manifest, required_ids)
        asset.write_text(svg, encoding="utf-8")
        manifest["glyphs"].clear()
        assert inventory_errors(root, manifest, required_ids)
        manifest["bindings"].clear()
        assert inventory_errors(root, manifest, required_ids)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--staged-root", type=Path, help="check the packaged artwork directory")
    args = parser.parse_args()
    if args.self_check:
        self_check()
        print("icon provenance: self-check OK")
        return 0
    try:
        errors = (check_staged_package(ROOT, args.staged_root) if args.staged_root
                  else check_source_tree(ROOT))
    except (OSError, KeyError, TypeError, ValueError, ET.ParseError) as error:
        errors = [str(error)]
    if errors:
        print("icon provenance: FAILED", file=sys.stderr)
        for error in errors:
            print(f"  {error}", file=sys.stderr)
        return 1
    print("icon provenance: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
