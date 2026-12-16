#!/usr/bin/env python3
"""Stage, generate, and verify AppImage update metadata for a release.

The AppImage desktop entry carries the AppImage manager metadata fields, with
X-AppImage-Version generated from the release/dry-run version at build time.
The AppImage embeds gh-releases-zsync update information and publishes the
matching .zsync asset beside the AppImage.

Run from the repository root:
  python3 scripts/check-appimage-metadata.py --self-check
  python3 scripts/check-appimage-metadata.py
"""
from __future__ import annotations

import argparse
from pathlib import Path
import re
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
DESKTOP = ROOT / "packaging" / "pictura.desktop"
WORKFLOW = ROOT / ".github" / "workflows" / "appimage.yml"
HOMEPAGE = "https://github.com/KookaStudio/KookaPictura"
APP_NAME = "Kooka Pictura"
UPDATE_TAG = "latest"
APP_PREFIX = "KookaPictura"

METADATA_KEYS = (
    "X-AppImage-Homepage",
    "X-AppImage-Name",
    "X-AppImage-Version",
    "X-AppImage-Arch",
    "X-AppImage-UpdateURL",
)

_TOKEN = re.compile(r"^[A-Za-z0-9_.+~-]+$")


def _token(label: str, value: str) -> str:
    if not isinstance(value, str) or not value:
        raise ValueError(f"{label} must not be empty")
    if value != value.strip() or not _TOKEN.match(value):
        raise ValueError(f"{label} contains unsupported characters: {value!r}")
    return value


def _line_value(label: str, value: str) -> str:
    if not isinstance(value, str) or not value:
        raise ValueError(f"{label} must not be empty")
    if value != value.strip() or any(ch in value for ch in "\r\n\x00"):
        raise ValueError(f"{label} contains unsupported characters: {value!r}")
    return value


def parse_desktop(path: Path) -> dict[str, dict[str, str]]:
    sections: dict[str, dict[str, str]] = {}
    current: str | None = None
    for lineno, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("[") and line.endswith("]"):
            current = line[1:-1]
            sections.setdefault(current, {})
            continue
        if current is None or "=" not in line:
            raise ValueError(f"{path}:{lineno}: malformed desktop entry line")
        key, value = line.split("=", 1)
        sections[current][key.strip()] = value.strip()
    return sections


def stage_desktop_text(
    text: str,
    *,
    version: str,
    arch: str,
    homepage: str = HOMEPAGE,
    name: str = APP_NAME,
) -> str:
    homepage = _line_value("homepage", homepage)
    name = _line_value("name", name)
    version = _token("version", version)
    arch = _token("arch", arch)
    fields = {
        "X-AppImage-Homepage": homepage,
        "X-AppImage-Name": name,
        "X-AppImage-Version": version,
        "X-AppImage-Arch": arch,
        "X-AppImage-UpdateURL": homepage,
    }
    lines = text.splitlines()
    out: list[str] = []
    in_desktop = False
    found_desktop = False
    inserted = False
    for raw in lines:
        stripped = raw.strip()
        if stripped.startswith("[") and stripped.endswith("]"):
            if in_desktop and not inserted:
                out.extend(f"{key}={value}" for key, value in fields.items())
                inserted = True
            in_desktop = stripped == "[Desktop Entry]"
            found_desktop = found_desktop or in_desktop
            out.append(raw)
            continue
        if in_desktop and "=" in stripped and not stripped.startswith("#"):
            key = stripped.split("=", 1)[0].strip()
            if key in fields:
                continue
        out.append(raw)
    if not found_desktop:
        raise ValueError("desktop entry has no [Desktop Entry] section")
    if in_desktop and not inserted:
        out.extend(f"{key}={value}" for key, value in fields.items())
    return "\n".join(out) + "\n"


def stage_desktop(
    source: Path,
    dest: Path,
    *,
    version: str,
    arch: str,
    homepage: str = HOMEPAGE,
    name: str = APP_NAME,
) -> None:
    dest.write_text(
        stage_desktop_text(
            source.read_text(encoding="utf-8"),
            version=version,
            arch=arch,
            homepage=homepage,
            name=name,
        ),
        encoding="utf-8",
    )


def update_information(
    owner: str,
    repo: str,
    arch: str,
    *,
    app: str = APP_PREFIX,
    tag: str = UPDATE_TAG,
) -> str:
    owner = _token("owner", owner)
    repo = _token("repo", repo)
    arch = _token("arch", arch)
    app = _token("app", app)
    tag = _token("tag", tag)
    return f"gh-releases-zsync|{owner}|{repo}|{tag}|{app}-*-{arch}.AppImage.zsync"


def verify_desktop(
    path: Path,
    *,
    version: str,
    arch: str,
    homepage: str = HOMEPAGE,
    name: str = APP_NAME,
) -> None:
    entry = parse_desktop(path).get("Desktop Entry")
    if entry is None:
        raise ValueError(f"{path}: missing [Desktop Entry]")
    expected = {
        "X-AppImage-Homepage": homepage,
        "X-AppImage-Name": name,
        "X-AppImage-Version": version,
        "X-AppImage-Arch": arch,
        "X-AppImage-UpdateURL": homepage,
    }
    for key, want in expected.items():
        got = entry.get(key)
        if got != want:
            raise ValueError(f"{path}: {key} is {got!r}, expected {want!r}")


def verify_zsync(path: Path, appimage_name: str) -> None:
    head = path.read_bytes()[:4096].decode("latin-1")
    fields: dict[str, str] = {}
    for line in head.splitlines():
        if not line.strip():
            break
        if ":" not in line:
            continue
        key, value = line.split(":", 1)
        fields.setdefault(key.strip().lower(), value.strip())
    filename = fields.get("filename")
    if filename != appimage_name:
        raise ValueError(f"{path}: Filename is {filename!r}, expected {appimage_name!r}")
    url = fields.get("url")
    if not url or url.rsplit("/", 1)[-1] != appimage_name:
        raise ValueError(f"{path}: URL is {url!r}, expected to name {appimage_name!r}")
    sha = fields.get("sha-1")
    if not sha or not re.fullmatch(r"[0-9a-fA-F]{40}", sha):
        raise ValueError(f"{path}: missing or malformed SHA-1 header")


def workflow_errors(text: str) -> list[str]:
    required = [
        "check-appimage-metadata.py stage",
        "check-appimage-metadata.py update-info",
        "check-appimage-metadata.py verify",
        "check-appimage-metadata.py verify-zsync",
        "LDAI_UPDATE_INFORMATION",
        "LDAI_VERSION",
        "apt-get install -y -qq zsync",
        "KookaPictura-*-${{ matrix.arch }}.AppImage.zsync",
        "KookaPictura-*.AppImage.zsync --clobber",
        'grep -aF "$upinfo" "$appimage"',
    ]
    return [f"appimage.yml is missing {token!r}" for token in required if token not in text]


def _expect_raises(fn, needle: str) -> None:
    try:
        fn()
    except ValueError as error:
        if needle not in str(error):
            raise AssertionError(f"expected error containing {needle!r}, got {error!r}") from error
    else:
        raise AssertionError(f"expected ValueError containing {needle!r}")


def test_stage_desktop_fields() -> None:
    base = DESKTOP.read_text(encoding="utf-8")
    for arch in ("x86_64", "aarch64"):
        staged = stage_desktop_text(base, version="0.5.0", arch=arch)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "pictura.desktop"
            path.write_text(staged, encoding="utf-8")
            verify_desktop(path, version="0.5.0", arch=arch)
        for key in METADATA_KEYS:
            assert staged.count(f"{key}=") == 1, (key, staged)
        assert staged.count("X-AppImage-Version=0.5.0") == 1
        assert staged.count(f"X-AppImage-Arch={arch}") == 1
        assert staged == stage_desktop_text(staged, version="0.5.0", arch=arch)


def test_desktop_version_is_build_time() -> None:
    base = DESKTOP.read_text(encoding="utf-8")
    assert "X-AppImage-Version=" not in base
    first = stage_desktop_text(base, version="0.5.0", arch="x86_64")
    second = stage_desktop_text(base, version="0.0.0~pr1873", arch="x86_64")
    assert "X-AppImage-Version=0.5.0" in first
    assert "X-AppImage-Version=0.0.0~pr1873" in second


def test_stage_rejects_invalid_input() -> None:
    base = DESKTOP.read_text(encoding="utf-8")
    _expect_raises(
        lambda: stage_desktop_text("Name=No Section\n", version="0.5.0", arch="x86_64"),
        "no [Desktop Entry]",
    )
    _expect_raises(
        lambda: stage_desktop_text(base, version="", arch="x86_64"),
        "version",
    )
    _expect_raises(
        lambda: stage_desktop_text(base, version="0.5.0\nX=bad", arch="x86_64"),
        "version",
    )
    _expect_raises(
        lambda: stage_desktop_text(base, version="0.5.0", arch="x86_64 arm"),
        "arch",
    )


def test_update_information_patterns() -> None:
    for arch in ("x86_64", "aarch64"):
        assert update_information("KookaStudio", "KookaPictura", arch) == (
            f"gh-releases-zsync|KookaStudio|KookaPictura|latest|"
            f"KookaPictura-*-{arch}.AppImage.zsync"
        )
    _expect_raises(lambda: update_information("Kooka|Studio", "KookaPictura", "x86_64"), "owner")
    _expect_raises(lambda: update_information("KookaStudio", "", "x86_64"), "repo")


def test_verify_zsync_header() -> None:
    appimage = "KookaPictura-0.5.0-x86_64.AppImage"
    good = (
        f"Filename: {appimage}\n"
        f"URL: {appimage}\n"
        "SHA-1: 0123456789abcdef0123456789abcdef01234567\n"
        "Blocksize: 2048\n"
        "Length: 1234\n"
        "\n"
        "zsync: 0.6.2\n"
    )
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / f"{appimage}.zsync"
        path.write_text(good, encoding="utf-8")
        verify_zsync(path, appimage)
        path.write_text(good.replace(f"Filename: {appimage}", "Filename: other.AppImage"), encoding="utf-8")
        _expect_raises(lambda: verify_zsync(path, appimage), "Filename")
        path.write_text(good.replace("0123456789abcdef0123456789abcdef01234567", "bad"), encoding="utf-8")
        _expect_raises(lambda: verify_zsync(path, appimage), "SHA-1")


def test_workflow_wires_metadata() -> None:
    text = WORKFLOW.read_text(encoding="utf-8")
    assert workflow_errors(text) == []
    mutated = text.replace("LDAI_UPDATE_INFORMATION", "LDAI_SOMETHING_ELSE")
    assert workflow_errors(mutated) != []


def tree_check() -> list[str]:
    errors: list[str] = []
    version = (ROOT / "version.txt").read_text(encoding="utf-8").strip()
    try:
        base = DESKTOP.read_text(encoding="utf-8")
        if "X-AppImage-Version=" in base:
            errors.append("packaging/pictura.desktop hardcodes X-AppImage-Version")
        for arch in ("x86_64", "aarch64"):
            staged = stage_desktop_text(base, version=version, arch=arch)
            with tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / "pictura.desktop"
                path.write_text(staged, encoding="utf-8")
                verify_desktop(path, version=version, arch=arch)
    except (OSError, ValueError) as error:
        errors.append(str(error))
    errors.extend(workflow_errors(WORKFLOW.read_text(encoding="utf-8")))
    return errors


def self_check() -> int:
    tests = [
        test_stage_desktop_fields,
        test_desktop_version_is_build_time,
        test_stage_rejects_invalid_input,
        test_update_information_patterns,
        test_verify_zsync_header,
        test_workflow_wires_metadata,
    ]
    for test in tests:
        test()
        print(f"check-appimage-metadata: {test.__name__} OK")
    print("check-appimage-metadata: self-check OK")
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    sub = parser.add_subparsers(dest="command")

    stage = sub.add_parser("stage", help="write the AppImage desktop entry")
    stage.add_argument("--source", type=Path, required=True)
    stage.add_argument("--dest", type=Path, required=True)
    stage.add_argument("--version", required=True)
    stage.add_argument("--arch", required=True)
    stage.add_argument("--homepage", default=HOMEPAGE)
    stage.add_argument("--name", default=APP_NAME)

    info = sub.add_parser("update-info", help="print the gh-releases-zsync update information")
    info.add_argument("--owner", required=True)
    info.add_argument("--repo", required=True)
    info.add_argument("--arch", required=True)
    info.add_argument("--app", default=APP_PREFIX)
    info.add_argument("--tag", default=UPDATE_TAG)

    verify = sub.add_parser("verify", help="check a staged desktop entry")
    verify.add_argument("--desktop", type=Path, action="append", required=True)
    verify.add_argument("--version", required=True)
    verify.add_argument("--arch", required=True)
    verify.add_argument("--homepage", default=HOMEPAGE)
    verify.add_argument("--name", default=APP_NAME)

    zsync = sub.add_parser("verify-zsync", help="check a generated .zsync header")
    zsync.add_argument("--zsync", type=Path, required=True)
    zsync.add_argument("--appimage", required=True)
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    if args.self_check:
        return self_check()
    if args.command is None:
        errors = tree_check()
        for error in errors:
            print(f"check-appimage-metadata: FAIL: {error}", file=sys.stderr)
        if errors:
            return 1
        print("check-appimage-metadata: OK")
        return 0
    if args.command == "stage":
        stage_desktop(
            args.source,
            args.dest,
            version=args.version,
            arch=args.arch,
            homepage=args.homepage,
            name=args.name,
        )
        return 0
    if args.command == "update-info":
        print(update_information(args.owner, args.repo, args.arch, app=args.app, tag=args.tag))
        return 0
    if args.command == "verify":
        for desktop in args.desktop:
            verify_desktop(
                desktop,
                version=args.version,
                arch=args.arch,
                homepage=args.homepage,
                name=args.name,
            )
        return 0
    if args.command == "verify-zsync":
        verify_zsync(args.zsync, args.appimage)
        return 0
    raise AssertionError(f"unknown command {args.command}")


if __name__ == "__main__":
    sys.exit(main())
