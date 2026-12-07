"""Paths and bindings shared by the desktop artwork tools."""

import json
from pathlib import Path, PurePosixPath
import re

ICON_DIR = Path("assets/icons")
APP_MAP = ICON_DIR / "app-map.json"
SOL_CATALOG = Path("assets/icon-library/glyphs")
ASSET_PATH = re.compile(r"(icons|ui|icon-library/glyphs)/[a-zA-Z0-9][a-zA-Z0-9_.-]*\.svg")
GLYPH_ID = re.compile(r"[a-z0-9][a-z0-9_-]*")


def catalog_id(name: str) -> bool:
    return bool(GLYPH_ID.fullmatch(name)) and not re.match(r"(?:f[0-9]+$|cr_|cur_|cursor)", name)


def unique_object(items: list[tuple]) -> dict:
    record = {}
    for key, value in items:
        if key in record:
            raise ValueError(f"duplicate key: {key}")
        record[key] = value
    return record


def load_map(path: Path) -> dict:
    result = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_object)
    if not isinstance(result, dict):
        raise ValueError(f"{path}: expected an object")
    for key in ("bindings", "glyphs"):
        if not isinstance(result.get(key), dict):
            raise ValueError(f"{path}: missing {key} object")
    return result


def icon_relative_path(path: str) -> Path:
    if not isinstance(path, str) or not ASSET_PATH.fullmatch(path):
        raise ValueError(f"invalid icon path: {path!r}")
    return Path(PurePosixPath(path))


def icon_asset(icon_id: str, entries: dict) -> Path:
    return Path("assets") / icon_relative_path(entries[icon_id]["asset"])
