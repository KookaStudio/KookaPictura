#!/usr/bin/env python3
"""Check an installed Flatpak without granting it any extra permissions."""

import argparse
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

APP = "io.github.KookaStudio.KookaPictura"
WIDTH, HEIGHT = 37, 23


def sample_png():
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 2, 0, 0, 0)
    pixels = (b"\0" + b"\x20\x80\xe0" * WIDTH) * HEIGHT
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))


def check_confinement(source, sibling):
    # A launcher failure must never count as a denial. Use the same instance
    # to prove the app can create and read a private file.
    script = """
        set -eu
        test -f /.flatpak-info
        control=$(mktemp "$XDG_CACHE_HOME/portal-check.XXXXXXXX")
        trap 'rm -f "$control"' EXIT
        echo control > "$control"
        test "$(cat "$control")" = control
        for path do
            if test -r "$path"; then
                echo "Unexpected access to host file $path" >&2
                exit 1
            fi
        done
    """
    for path in (source, sibling):
        if not path.is_file():
            raise ValueError(f"Missing host fixture {path}")
    subprocess.run(["flatpak", "run", "--command=sh", APP, "-c", script,
                    "check-flatpak-portals", source, sibling], timeout=60, check=True)


def check_exports(listing, source, output, sibling):
    origins = {Path(line) for line in listing.splitlines() if line}
    for path in (source, output):
        if path not in origins:
            raise ValueError(f"No {APP} document grant for {path.name}")
    if sibling in origins or any(parent in origins for parent in sibling.parents):
        raise ValueError("Unselected sibling or directory was exported")
    with output.open("rb") as saved:
        header = saved.read(26)
    if (len(header) != 26 or header[:6] != b"8BPS\0\1"
            or header[14:22] != struct.pack(">II", HEIGHT, WIDTH)):
        raise ValueError("Expected a PSD saved from the generated image")


def self_check():
    with tempfile.TemporaryDirectory(prefix="portal test ") as directory:
        root = Path(directory)
        source, output, sibling = root / "in.png", root / "out.psd", root / "other"
        source.write_bytes(sample_png())
        output.write_bytes(b"8BPS\0\1" + bytes(8) + struct.pack(">II", 23, 37) + bytes(4))
        listing = f"{source}\n{output}\n"
        check_exports(listing, source, output, sibling)
        for invalid in ("", str(source), str(output),
                        listing + str(sibling), listing + str(root), listing):
            if invalid == listing:
                output.write_bytes(source.read_bytes())
            try:
                check_exports(invalid, source, output, sibling)
            except ValueError:
                continue
            raise ValueError("Accepted invalid portal evidence")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--desktop", action="store_true", help="exercise the real desktop choosers")
    mode.add_argument("--self-check", action="store_true", help="test evidence handling offline")
    args = parser.parse_args()
    if args.self_check:
        self_check()
        print("PASS portal evidence self-check")
        return

    with tempfile.TemporaryDirectory(prefix="pictura-portal-", dir=Path.home()) as directory:
        root = Path(directory)
        source, output, sibling = root / "open.png", root / "saved.psd", root / "private.txt"
        source.write_bytes(sample_png())
        sibling.write_text("unselected", encoding="utf-8")
        check_confinement(source, sibling)
        print("PASS sandbox home denial", flush=True)
        if args.desktop:
            print(f"File > Open {source}\nFile > Save As (Photoshop) {output}\n"
                  "Finish saving and quit the app. This temporary folder will be deleted.",
                  flush=True)
            subprocess.run(["flatpak", "run", APP], check=True)
            listing = subprocess.check_output(
                ["flatpak", "documents", "--columns=origin", APP], text=True, timeout=30
            )
            check_exports(listing, source, output, sibling)
            check_confinement(source, sibling)
            print("PASS desktop Open and Save As grants")


if __name__ == "__main__":
    main()
