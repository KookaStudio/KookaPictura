#!/usr/bin/env python3
"""Generate the winget, scoop, and AUR manifests for a release.

The templates under packaging/package-managers/ carry @TOKEN@ placeholders for
the version and the SHA-256 of each release asset they install. `generate`
hashes the downloaded assets and writes the filled manifests; the release
workflow (.github/workflows/package-manifests.yml) attaches them to the release.

Run from the repository root:
  python3 scripts/package-manifests.py --self-check
  python3 scripts/package-manifests.py
  python3 scripts/package-manifests.py generate --version v0.5.0 --assets DIR --out DIR
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
TEMPLATES = ROOT / "packaging" / "package-managers"
WORKFLOW = ROOT / ".github" / "workflows" / "package-manifests.yml"
RELEASE_WORKFLOW = ROOT / ".github" / "workflows" / "release-please.yml"
UPDATER = ROOT / "crates" / "pictura-app" / "cpp" / "update_package.cpp"
RELEASES = "https://github.com/KookaStudio/KookaPictura/releases/download"
WINGET_DIR = "winget/manifests/k/KookaStudio/KookaPictura/{version}"

# Template (relative to TEMPLATES) -> output path (relative to --out).
OUTPUTS = {
    "winget/KookaStudio.KookaPictura.yaml.in": f"{WINGET_DIR}/KookaStudio.KookaPictura.yaml",
    "winget/KookaStudio.KookaPictura.installer.yaml.in": f"{WINGET_DIR}/KookaStudio.KookaPictura.installer.yaml",
    "winget/KookaStudio.KookaPictura.locale.en-US.yaml.in": f"{WINGET_DIR}/KookaStudio.KookaPictura.locale.en-US.yaml",
    "scoop/kooka-pictura.json.in": "scoop/kooka-pictura.json",
    "aur/PKGBUILD.in": "aur/kooka-pictura-bin/PKGBUILD",
    "aur/SRCINFO.in": "aur/kooka-pictura-bin/.SRCINFO",
}

# Token -> release asset name pattern hashed into it.
ASSETS = {
    "SHA256_SETUP": "KookaPictura-{version}-windows-x64-setup.exe",
    "SHA256_PORTABLE": "KookaPictura-{version}-windows-x64-portable.zip",
    "SHA256_X86_64": "KookaPictura-{version}-x86_64.AppImage",
    "SHA256_AARCH64": "KookaPictura-{version}-aarch64.AppImage",
}

BUNDLE = "KookaPictura-{version}-package-manifests.tar.gz"
_VERSION = re.compile(r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)")
_PLACEHOLDER = re.compile(r"@([A-Z0-9_]+)@")


def release_version(tag: str) -> str:
    version = tag[1:] if tag.startswith("v") else tag
    if not _VERSION.fullmatch(version):
        raise ValueError(f"version must be X.Y.Z (no prerelease), got {tag!r}")
    return version


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def render(text: str, values: dict[str, str], label: str) -> str:
    def fill(match: re.Match[str]) -> str:
        if match.group(1) not in values:
            raise ValueError(f"{label}: unknown placeholder @{match.group(1)}@")
        return values[match.group(1)]

    return _PLACEHOLDER.sub(fill, text)


def manifests(tag: str, assets: Path) -> dict[str, str]:
    """Render every manifest in memory; raises before anything is written."""
    version = release_version(tag)
    values = {"VERSION": version}
    missing = []
    for token, pattern in ASSETS.items():
        path = assets / pattern.format(version=version)
        if path.is_file():
            values[token] = sha256(path)
        else:
            missing.append(path.name)
    if missing:
        raise ValueError(f"missing release assets in {assets}: {', '.join(missing)}")
    return {
        out.format(version=version): render(
            (TEMPLATES / template).read_text(encoding="utf-8"), values, template
        )
        for template, out in OUTPUTS.items()
    }


def generate(tag: str, assets: Path, out: Path) -> list[Path]:
    written = []
    for rel, text in manifests(tag, assets).items():
        path = out / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        written.append(path)
    return written


def yaml_scalars(text: str) -> dict[str, str]:
    """Top-level `Key: value` pairs of a flat winget manifest."""
    return dict(re.findall(r"^([A-Za-z]+): (.+)$", text, re.MULTILINE))


def pkgbuild_fields(path: Path) -> dict[str, list[str]]:
    """Source a PKGBUILD in bash and return its .SRCINFO-relevant arrays."""
    names = (
        "pkgname pkgver pkgrel pkgdesc url arch license depends provides conflicts options "
        "source_x86_64 source_aarch64 sha256sums_x86_64 sha256sums_aarch64"
    ).split()
    script = 'source "$1"; shift; for n; do declare -n v=$n; for e in "${v[@]}"; do printf "%s\\t%s\\n" "$n" "$e"; done; unset -n v; done'
    result = subprocess.run(
        ["bash", "-c", script, "pkgbuild", str(path), *names],
        check=True, capture_output=True, text=True,
    )
    fields: dict[str, list[str]] = {}
    for line in result.stdout.splitlines():
        name, _, value = line.partition("\t")
        fields.setdefault(name, []).append(value)
    return fields


def srcinfo_fields(text: str) -> dict[str, list[str]]:
    fields: dict[str, list[str]] = {}
    for line in text.splitlines():
        key, sep, value = line.strip().partition(" = ")
        if sep:
            fields.setdefault(key, []).append(value)
    return fields


def updater_suffixes(text: str) -> list[str]:
    start = text.index("QString packageAssetSuffix(")
    body = text[start:text.index("\n}\n", start)]
    return re.findall(r'QStringLiteral\("([^"]+)"\)', body)


def workflow_errors(workflow: str, release: str) -> list[str]:
    errors = []
    for needle in (
        "workflow_call:",
        "workflow_dispatch:",
        "group: package-manifests-",
        "gh release download",
        "scripts/package-manifests.py generate",
        "-package-manifests.tar.gz",
        "--clobber",
    ):
        if needle not in workflow:
            errors.append(f"package-manifests.yml lacks {needle!r}")
    for pattern in ASSETS.values():
        asset = pattern.replace("{version}", "$version")
        if f'"{asset}"' not in workflow:
            errors.append(f"package-manifests.yml does not download {asset}")
    job = re.search(r"^  package-manifests:\n((?:    .*\n?)+)", release, re.MULTILINE)
    if not job:
        errors.append("release-please.yml has no package-manifests job")
    else:
        body = job.group(1)
        if "needs: [release-please, appimage, windows]" not in body:
            errors.append("release-please.yml package-manifests must need appimage and windows")
        if "uses: ./.github/workflows/package-manifests.yml" not in body:
            errors.append("release-please.yml package-manifests does not call the workflow")
        if "tag: ${{ needs.release-please.outputs.tag_name }}" not in body:
            errors.append("release-please.yml package-manifests does not pass the tag")
    return errors


def tree_check() -> list[str]:
    errors = []
    for template in OUTPUTS:
        path = TEMPLATES / template
        if not path.is_file():
            errors.append(f"missing template {path.relative_to(ROOT)}")
            continue
        unknown = set(_PLACEHOLDER.findall(path.read_text(encoding="utf-8"))) - {"VERSION", *ASSETS}
        if unknown:
            errors.append(f"{template}: unknown placeholders {sorted(unknown)}")
    errors += workflow_errors(
        WORKFLOW.read_text(encoding="utf-8"), RELEASE_WORKFLOW.read_text(encoding="utf-8")
    )
    return errors


# --- self-check -------------------------------------------------------------


def _fake_assets(root: Path, version: str) -> dict[str, str]:
    """Write distinct fake assets; returns token -> expected SHA-256."""
    sums = {}
    for token, pattern in ASSETS.items():
        data = f"fake {token} {version}\n".encode()
        (root / pattern.format(version=version)).write_bytes(data)
        sums[token] = hashlib.sha256(data).hexdigest()
    return sums


def _generated(tag: str = "v0.5.0") -> tuple[Path, dict[str, str]]:
    tmp = Path(tempfile.mkdtemp(prefix="package-manifests-"))
    (tmp / "assets").mkdir()
    sums = _fake_assets(tmp / "assets", release_version(tag))
    generate(tag, tmp / "assets", tmp / "out")
    return tmp / "out", sums


def _expect_raises(fn, needle: str) -> None:
    try:
        fn()
    except ValueError as exc:
        assert needle in str(exc), f"{needle!r} not in {exc}"
        return
    raise AssertionError(f"expected ValueError containing {needle!r}")


def test_winget_manifests() -> None:
    out, sums = _generated("v0.5.0")
    folder = out / WINGET_DIR.format(version="0.5.0")
    names = sorted(p.name for p in folder.iterdir())
    assert names == [
        "KookaStudio.KookaPictura.installer.yaml",
        "KookaStudio.KookaPictura.locale.en-US.yaml",
        "KookaStudio.KookaPictura.yaml",
    ], names
    types = set()
    for path in folder.iterdir():
        text = path.read_text(encoding="utf-8")
        fields = yaml_scalars(text)
        assert fields["PackageIdentifier"] == "KookaStudio.KookaPictura", path.name
        assert fields["PackageVersion"] == "0.5.0", path.name
        assert fields["ManifestVersion"] == "1.6.0", path.name
        assert "\t" not in text and "@" not in text, path.name
        types.add(fields["ManifestType"])
    assert types == {"version", "installer", "defaultLocale"}, types
    installer = (folder / "KookaStudio.KookaPictura.installer.yaml").read_text(encoding="utf-8")
    fields = yaml_scalars(installer)
    assert fields["InstallerType"] == "nullsoft"
    assert fields["Scope"] == "machine"
    assert fields["ProductCode"] == "KookaPictura"
    assert installer.count("- Architecture:") == 1 and "- Architecture: x64" in installer
    url = f"{RELEASES}/v0.5.0/KookaPictura-0.5.0-windows-x64-setup.exe"
    assert f"  InstallerUrl: {url}\n" in installer
    assert f"  InstallerSha256: {sums['SHA256_SETUP']}\n" in installer
    nsi = (ROOT / "packaging" / "windows" / "installer.nsi").read_text(encoding="utf-8")
    assert "CurrentVersion\\Uninstall\\KookaPictura" in nsi, "ProductCode must be the uninstall key"
    assert "RequestExecutionLevel admin" in nsi, "Scope machine needs the admin installer"


def test_scoop_manifest() -> None:
    out, sums = _generated("0.5.0")
    manifest = json.loads((out / "scoop" / "kooka-pictura.json").read_text(encoding="utf-8"))
    assert manifest["version"] == "0.5.0"
    arch = manifest["architecture"]["64bit"]
    assert arch["url"] == f"{RELEASES}/v0.5.0/KookaPictura-0.5.0-windows-x64-portable.zip"
    assert arch["hash"] == sums["SHA256_PORTABLE"]
    assert manifest["bin"] == "bin\\pictura.exe"
    assert manifest["shortcuts"] == [["bin\\pictura.exe", "Kooka Pictura"]]
    assert manifest["checkver"]["github"] == "https://github.com/KookaStudio/KookaPictura"
    auto = manifest["autoupdate"]["architecture"]["64bit"]["url"]
    assert auto == f"{RELEASES}/v$version/KookaPictura-$version-windows-x64-portable.zip"
    assert "0.5.0" not in auto, "autoupdate must not pin this release"


def test_aur_package() -> None:
    out, sums = _generated("v0.5.0")
    folder = out / "aur" / "kooka-pictura-bin"
    fields = pkgbuild_fields(folder / "PKGBUILD")
    assert fields["pkgname"] == ["kooka-pictura-bin"]
    assert fields["pkgver"] == ["0.5.0"]
    assert fields["arch"] == ["x86_64", "aarch64"]
    for arch, token in (("x86_64", "SHA256_X86_64"), ("aarch64", "SHA256_AARCH64")):
        asset = f"KookaPictura-0.5.0-{arch}.AppImage"
        assert fields[f"source_{arch}"] == [f"{asset}::{RELEASES}/v0.5.0/{asset}"], arch
        assert fields[f"sha256sums_{arch}"] == [sums[token]], arch
    srcinfo = srcinfo_fields((folder / ".SRCINFO").read_text(encoding="utf-8"))
    assert srcinfo.pop("pkgbase") == fields["pkgname"]
    assert srcinfo == fields, (srcinfo, fields)
    text = (folder / "PKGBUILD").read_text(encoding="utf-8")
    assert "--appimage-extract" in text
    assert 'prefix=/opt/kooka-pictura' in text
    assert 'ln -s "$prefix/bin/pictura" "$pkgdir/usr/bin/pictura"' in text
    assert 'echo aur > "$pkgdir$prefix/share/kooka-pictura/package-method"' in text
    assert 'QStringLiteral("aur")' in UPDATER.read_text(encoding="utf-8"), "updater must know the marker"
    marker = (ROOT / ".github" / "actions" / "linux-bundle" / "action.yml").read_text(encoding="utf-8")
    assert "AppDir/usr/share/kooka-pictura/package-method" in marker, "marker path moved"
    assert fields["depends"] == ["fontconfig", "freetype2", "gmp", "libglvnd", "libx11", "libxcb"]
    subprocess.run(["bash", "-n", str(folder / "PKGBUILD")], check=True)


def test_aur_package_modes() -> None:
    """Run the real package() over an extracted tree with --appimage-extract's modes."""
    out, _ = _generated("v0.5.0")
    work = Path(tempfile.mkdtemp(prefix="package-manifests-modes-"))
    tree = work / "src" / "squashfs-root" / "usr"
    files = {
        "bin/pictura": 0o755,
        "lib/libQt6Core.so.6": 0o644,
        "plugins/platforms/libqxcb.so": 0o755,
        "share/applications/pictura.desktop": 0o644,
        "share/icons/hicolor/512x512/apps/pictura.png": 0o644,
        "share/metainfo/pictura.metainfo.xml": 0o644,
        "share/doc/libfoo/copyright": 0o666,
        "share/kooka-pictura/package-method": 0o644,
    }
    for rel, mode in files.items():
        path = tree / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(rel + "\n")
        path.chmod(mode)
    for path in sorted(tree.rglob("*"), reverse=True) + [tree, tree.parent]:
        if path.is_dir():
            path.chmod(0o700)
    pkg = work / "pkg"
    subprocess.run(
        ["bash", "-c", 'set -e; source "$1"; cd "$2"; pkgdir=$3; package', "pkgbuild",
         str(out / "aur" / "kooka-pictura-bin" / "PKGBUILD"), str(work / "src"), str(pkg)],
        check=True,
    )
    opt = pkg / "opt" / "kooka-pictura"
    assert (opt / "bin" / "pictura").is_file()
    assert (opt / "share" / "doc" / "libfoo" / "copyright").is_file(), "doc must stay private"
    assert (opt / "share" / "kooka-pictura" / "package-method").read_text() == "aur\n"
    for rel in ("applications/pictura.desktop", "icons/hicolor/512x512/apps/pictura.png",
                "metainfo/pictura.metainfo.xml"):
        assert (pkg / "usr" / "share" / rel).is_file(), rel
    link = pkg / "usr" / "bin" / "pictura"
    assert link.is_symlink() and str(link.readlink()) == "/opt/kooka-pictura/bin/pictura"
    for path in [pkg, *pkg.rglob("*")]:
        if path.is_symlink():
            continue
        mode = path.stat().st_mode & 0o777
        rel = path.relative_to(pkg)
        if path.is_dir():
            assert mode == 0o755, f"{rel} is {oct(mode)}"
        else:
            assert mode & 0o022 == 0, f"{rel} is writable by others: {oct(mode)}"
            assert mode & 0o044 == 0o044, f"{rel} is not readable by all: {oct(mode)}"
    assert (opt / "bin" / "pictura").stat().st_mode & 0o111 == 0o111, "binary lost +x"
    assert (opt / "lib" / "libQt6Core.so.6").stat().st_mode & 0o111 == 0


def test_refused_input() -> None:
    for tag in ("", "v", "0.5", "0.6.0-rc.1", "v01.2.3", "0.5.0\n", "latest"):
        _expect_raises(lambda tag=tag: release_version(tag), "X.Y.Z")
    tmp = Path(tempfile.mkdtemp(prefix="package-manifests-"))
    (tmp / "assets").mkdir()
    _fake_assets(tmp / "assets", "0.5.0")
    (tmp / "assets" / "KookaPictura-0.5.0-aarch64.AppImage").unlink()
    _expect_raises(
        lambda: generate("v0.5.0", tmp / "assets", tmp / "out"),
        "KookaPictura-0.5.0-aarch64.AppImage",
    )
    _expect_raises(lambda: generate("0.6.0-rc.1", tmp / "assets", tmp / "out"), "X.Y.Z")
    assert not (tmp / "out").exists(), "a refused generation wrote files"
    _expect_raises(lambda: render("@NOPE@", {"VERSION": "1.0.0"}, "t"), "@NOPE@")


def test_release_wiring() -> None:
    workflow = WORKFLOW.read_text(encoding="utf-8")
    release = RELEASE_WORKFLOW.read_text(encoding="utf-8")
    assert workflow_errors(workflow, release) == []
    broken = release.replace("needs: [release-please, appimage, windows]", "needs: release-please")
    assert any("appimage and windows" in e for e in workflow_errors(workflow, broken))
    assert any("--clobber" in e for e in workflow_errors(workflow.replace("--clobber", ""), release))


def test_updater_ignores_bundle() -> None:
    suffixes = updater_suffixes(UPDATER.read_text(encoding="utf-8"))
    assert "-x86_64.AppImage" in suffixes and "-windows-x64-portable.zip" in suffixes, suffixes
    bundle = BUNDLE.format(version="0.5.0")
    clashes = [s for s in suffixes if bundle.endswith(s)]
    assert not clashes, clashes


def self_check() -> int:
    tests = [
        test_winget_manifests,
        test_scoop_manifest,
        test_aur_package,
        test_aur_package_modes,
        test_refused_input,
        test_release_wiring,
        test_updater_ignores_bundle,
    ]
    for test in tests:
        test()
        print(f"package-manifests: {test.__name__} OK")
    print("package-manifests: self-check OK")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    sub = parser.add_subparsers(dest="command")
    gen = sub.add_parser("generate", help="write the manifests for a release")
    gen.add_argument("--version", required=True, help="release tag or version, e.g. v0.5.0")
    gen.add_argument("--assets", type=Path, required=True, help="directory with the release assets")
    gen.add_argument("--out", type=Path, required=True)
    args = parser.parse_args(argv)
    if args.self_check:
        return self_check()
    if args.command == "generate":
        try:
            written = generate(args.version, args.assets, args.out)
        except ValueError as exc:
            print(f"package-manifests: FAIL: {exc}", file=sys.stderr)
            return 1
        for path in written:
            print(f"package-manifests: wrote {path}")
        return 0
    errors = tree_check()
    for error in errors:
        print(f"package-manifests: FAIL: {error}", file=sys.stderr)
    if errors:
        return 1
    print("package-manifests: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
