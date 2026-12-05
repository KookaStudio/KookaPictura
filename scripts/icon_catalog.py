"""Paths and resource bindings shared by the desktop icon tools."""

from pathlib import Path
import re
import xml.etree.ElementTree as ET


ICON_DIR = Path("assets/icons")
APP_MAP = ICON_DIR / "app-map.json"
SOL_CATALOG = Path("assets/icon-library/glyphs")


def catalog_id(name: str) -> bool:
    return bool(re.fullmatch(r"[a-z0-9][a-z0-9_-]*", name)) and not re.match(
        r"(?:f[0-9]+$|cr_|cur_|cursor)", name
    )


def icon_asset(icon_id: str, entries: dict) -> Path:
    record = entries[icon_id]
    asset = record.get("asset", icon_id) if isinstance(record, dict) else None
    if not isinstance(asset, str) or not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9._-]*", asset):
        raise ValueError(f"{icon_id}: invalid render asset ID")
    return ICON_DIR / f"{asset}.svg"


def resource_icons(qrc: ET.Element) -> list[tuple[str, str]]:
    icons = []
    for block in qrc.findall("qresource"):
        if block.get("prefix") != "/":
            continue
        for file in block.findall("file"):
            source = file.text or ""
            public = file.get("alias", source)
            if public.startswith("icons/") and public.endswith(".svg"):
                icons.append((public.removeprefix("icons/").removesuffix(".svg"), source))
    return icons
