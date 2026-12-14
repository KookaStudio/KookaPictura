#!/usr/bin/env python3
"""Generate the AVIF test fixtures (#1834).

Run through ``python3 scripts/generate-fixtures.py --avif``. Needs ffmpeg with
libaom-av1 and Pillow with AVIF support. Neither encoder is rav1e, so the
fixtures are independent of the application's encoder.

The colour images are 16x12 and follow the 16-bit formula in ``rgb16``.
``gray16`` is the grayscale formula and ``alpha8`` is the alpha ramp. ffmpeg
encodes the formula at 8, 10 and 12 bits, and Pillow (libavif with aom) adds
the alpha, premultiplied and metadata fixtures. The grid, transform, CICP,
sequence and HEIC fixtures re-wrap libaom payloads in a container built here,
because neither tool writes those boxes.
"""

from __future__ import annotations

import io
import struct
import subprocess
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "crates/pictura-codec/tests/fixtures/avif"
ICC = ROOT / "crates/pictura-codec/tests/fixtures/psd_icc_rgb.icc"
W, H = 16, 12


def rgb16(x: int, y: int) -> tuple[int, int, int]:
    return (x * 4000 + 2000, y * 5000 + 3000, (x + y) * 2000 + 4000)


def gray16(x: int, y: int) -> int:
    return (x + y) * 2400 + 1000


def alpha8(x: int, _y: int) -> int:
    return min(255, x * 17)


def to8(v: int) -> int:
    return (v * 255 + 32767) // 65535


def grid16(x: int, y: int) -> tuple[int, int, int]:
    return (x * 500 + 1000, y * 500 + 1000, (x + y) * 250 + 1000)


def raw_rgb48(x0: int = 0, y0: int = 0, w: int = W, h: int = H, formula=rgb16) -> bytes:
    out = bytearray()
    for y in range(y0, y0 + h):
        for x in range(x0, x0 + w):
            out += struct.pack("<3H", *formula(x, y))
    return bytes(out)


def raw_gray16() -> bytes:
    return b"".join(struct.pack("<H", gray16(x, y)) for y in range(H) for x in range(W))


def ffmpeg(raw: bytes, in_fmt: str, out_fmt: str, size: tuple[int, int]) -> bytes:
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "in.raw"
        dst = Path(tmp) / "out.avif"
        src.write_bytes(raw)
        subprocess.run(
            ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", in_fmt,
             "-s", f"{size[0]}x{size[1]}", "-i", str(src), "-frames:v", "1",
             "-c:v", "libaom-av1", "-crf", "8", "-still-picture", "1",
             "-pix_fmt", out_fmt, str(dst)],
            check=True,
        )
        return dst.read_bytes()


# ---- a minimal ISOBMFF reader, enough to lift libaom's payload and av1C ----

def boxes(data: bytes):
    at = 0
    while at + 8 <= len(data):
        size, kind = struct.unpack_from(">I4s", data, at)
        header = 8
        if size == 1:
            size = struct.unpack_from(">Q", data, at + 8)[0]
            header = 16
        elif size == 0:
            size = len(data) - at
        yield kind, data[at + header:at + size]
        at += size


def child(data: bytes, kind: bytes) -> bytes:
    return next(body for k, body in boxes(data) if k == kind)


def payload_and_config(avif: bytes) -> tuple[bytes, bytes]:
    """The primary item's AV1 payload and its raw av1C box."""
    meta = child(avif, b"meta")[4:]
    primary = struct.unpack_from(">H", child(meta, b"pitm"), 4)[0]
    iloc = child(meta, b"iloc")
    version = iloc[0]
    sizes = iloc[4]
    off_size, len_size = sizes >> 4, sizes & 15
    base_size = iloc[5] >> 4
    index_size = iloc[5] & 15 if version in (1, 2) else 0
    at = 6
    if version < 2:
        count = struct.unpack_from(">H", iloc, at)[0]
        at += 2
    else:
        count = struct.unpack_from(">I", iloc, at)[0]
        at += 4

    def read(n: int) -> int:
        nonlocal at
        value = int.from_bytes(iloc[at:at + n], "big") if n else 0
        at += n
        return value

    for _ in range(count):
        item = read(2 if version < 2 else 4)
        if version in (1, 2):
            read(2)
        read(2)
        base = read(base_size)
        extents = read(2)
        parts = []
        for _ in range(extents):
            read(index_size)
            offset = read(off_size)
            length = read(len_size)
            parts.append(avif[base + offset:base + offset + length])
        if item == primary:
            ipco = child(child(meta, b"iprp"), b"ipco")
            av1c = next(body for k, body in boxes(ipco) if k == b"av1C")
            return b"".join(parts), box(b"av1C", av1c)
    raise ValueError("no primary item")


# ---- a minimal AVIF writer for the boxes the encoders do not write ----

def box(kind: bytes, body: bytes) -> bytes:
    return struct.pack(">I4s", 8 + len(body), kind) + body


def full(kind: bytes, version: int, flags: int, body: bytes) -> bytes:
    return box(kind, struct.pack(">I", (version << 24) | flags) + body)


def nclx(cp: int, tc: int, mc: int, full_range: bool) -> bytes:
    return box(b"colr", b"nclx" + struct.pack(">HHHB", cp, tc, mc, 0x80 if full_range else 0))


def ispe(w: int, h: int) -> bytes:
    return full(b"ispe", 0, 0, struct.pack(">II", w, h))


def pixi(depth: int, channels: int) -> bytes:
    return full(b"pixi", 0, 0, bytes([channels] + [depth] * channels))


def container(items: list[dict], primary: int, brands: tuple[bytes, ...] = (b"avif", b"mif1", b"miaf"),
              refs: list[tuple[bytes, int, list[int]]] = ()) -> bytes:
    """Items carry id, type, data, props (a list of (box, essential))."""
    props: list[bytes] = []
    assoc = []
    for item in items:
        indices = []
        for prop, essential in item.get("props", []):
            if prop not in props:
                props.append(prop)
            indices.append((props.index(prop) + 1) | (0x80 if essential else 0))
        assoc.append((item["id"], indices))
    ftyp = box(b"ftyp", brands[0] + b"\0\0\0\0" + b"".join(brands))
    hdlr = full(b"hdlr", 0, 0, b"\0\0\0\0pict" + b"\0" * 12 + b"\0")
    pitm = full(b"pitm", 0, 0, struct.pack(">H", primary))
    infe = b"".join(
        full(b"infe", 2, 1 if item.get("hidden") else 0,
             struct.pack(">HH", item["id"], 0) + item["type"] + b"\0"
             + (item["content_type"] + b"\0" if item["type"] == b"mime" else b""))
        for item in items
    )
    iinf = full(b"iinf", 0, 0, struct.pack(">H", len(items)) + infe)
    iref = full(b"iref", 0, 0, b"".join(
        box(kind, struct.pack(">HH", src, len(dst)) + b"".join(struct.pack(">H", d) for d in dst))
        for kind, src, dst in refs
    )) if refs else b""
    ipma = full(b"ipma", 0, 0, struct.pack(">I", len(assoc)) + b"".join(
        struct.pack(">HB", item_id, len(idx)) + bytes(idx) for item_id, idx in assoc
    ))
    iprp = box(b"iprp", box(b"ipco", b"".join(props)) + ipma)

    def build(offsets: list[int]) -> bytes:
        iloc = full(b"iloc", 0, 0, bytes([0x44, 0x00]) + struct.pack(">H", len(items)) + b"".join(
            struct.pack(">HHHII", item["id"], 0, 1, off, len(item["data"]))
            for item, off in zip(items, offsets)
        ))
        meta = full(b"meta", 0, 0, hdlr + pitm + iloc + iinf + iref + iprp)
        return ftyp + meta

    head = build([0] * len(items))
    at = len(head) + 8
    offsets = []
    for item in items:
        offsets.append(at)
        at += len(item["data"])
    return build(offsets) + box(b"mdat", b"".join(item["data"] for item in items))


def single(payload: bytes, av1c: bytes, depth: int, extra: list[tuple[bytes, bool]],
           colr: bytes, w: int = W, h: int = H) -> bytes:
    props = [(ispe(w, h), False), (pixi(depth, 3), False), (av1c, True), (colr, False)] + extra
    return container([{"id": 1, "type": b"av01", "data": payload, "props": props}], 1)


def grid() -> bytes:
    """A 2x2 grid of 64x64 tiles (MIAF's minimum tile size) of ``grid16``."""
    tile = 64
    tiles = []
    for ty in range(2):
        for tx in range(2):
            raw = raw_rgb48(tx * tile, ty * tile, tile, tile, grid16)
            tiles.append(payload_and_config(ffmpeg(raw, "rgb48le", "yuv444p", (tile, tile))))
    colr = nclx(2, 2, 2, False)
    av1c = tiles[0][1]
    side = 2 * tile
    items = [{"id": 1, "type": b"grid", "data": bytes([0, 0, 1, 1]) + struct.pack(">HH", side, side),
              "props": [(ispe(side, side), False), (colr, False), (pixi(8, 3), False)]}]
    for i, (payload, _) in enumerate(tiles):
        items.append({"id": 2 + i, "type": b"av01", "data": payload, "hidden": True,
                      "props": [(ispe(tile, tile), False), (av1c, True), (colr, False)]})
    return container(items, 1, refs=[(b"dimg", 1, [2, 3, 4, 5])])


def pillow(image: Image.Image, **options) -> bytes:
    out = io.BytesIO()
    image.save(out, "AVIF", quality=95, speed=6, **options)
    return out.getvalue()


def rgba_image() -> Image.Image:
    data = bytearray()
    for y in range(H):
        for x in range(W):
            data += bytes([to8(c) for c in rgb16(x, y)] + [alpha8(x, y)])
    return Image.frombytes("RGBA", (W, H), bytes(data))


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    files: dict[str, bytes] = {}
    files["rgb8-420.avif"] = ffmpeg(raw_rgb48(), "rgb48le", "yuv420p", (W, H))
    files["rgb8-444.avif"] = ffmpeg(raw_rgb48(), "rgb48le", "yuv444p", (W, H))
    files["rgb10.avif"] = ffmpeg(raw_rgb48(), "rgb48le", "yuv420p10le", (W, H))
    files["rgb12.avif"] = ffmpeg(raw_rgb48(), "rgb48le", "yuv444p12le", (W, H))
    files["mono8.avif"] = ffmpeg(raw_gray16(), "gray16le", "gray", (W, H))
    files["mono10.avif"] = ffmpeg(raw_gray16(), "gray16le", "gray10le", (W, H))
    rgba = rgba_image()
    files["rgba8.avif"] = pillow(rgba, subsampling="4:4:4")
    files["rgba8-prem.avif"] = pillow(rgba, subsampling="4:4:4", alpha_premultiplied=True)
    files["meta.avif"] = pillow(
        rgba.convert("RGB"), subsampling="4:4:4", icc_profile=ICC.read_bytes(),
        exif=b"Exif\0\0MM\0*\0\0\0\x08\0\x01\x01\x0e\0\x02\0\0\0\x06\0\0\0\x1a\0\0\0\0AVIF!\0",
        xmp=b'<x:xmpmeta xmlns:x="adobe:ns:meta/"><avif-fixture/></x:xmpmeta>',
    )
    payload, av1c = payload_and_config(files["rgb8-444.avif"])
    # libaom's own colour box: unspecified CICP, limited range.
    srgb = nclx(2, 2, 2, False)
    files["irot.avif"] = single(payload, av1c, 8, [(box(b"irot", b"\x01"), True)], srgb)
    files["imir.avif"] = single(payload, av1c, 8, [(box(b"imir", b"\x00"), True)], srgb)
    clap = box(b"clap", struct.pack(">IIIIiIiI", 10, 1, 8, 1, 1, 1, -1, 1))
    files["clap.avif"] = single(payload, av1c, 8, [(clap, True)], srgb)
    files["cicp-p3.avif"] = single(payload, av1c, 8, [], nclx(12, 13, 2, False))
    files["cicp-pq.avif"] = single(payload, av1c, 8, [], nclx(9, 16, 2, False))
    files["cicp-hlg.avif"] = single(payload, av1c, 8, [], nclx(9, 18, 2, False))
    files["grid.avif"] = grid()
    files["sequence.avif"] = box(b"ftyp", b"avis\0\0\0\0avismsf1iso8") + box(b"moov", b"") + box(b"mdat", payload)
    heic = single(payload, av1c, 8, [], srgb)
    files["heic-brand.avif"] = box(b"ftyp", b"heic\0\0\0\0mif1heic") + heic[len(box(b"ftyp", b"avif\0\0\0\0avifmif1miaf")):]
    for name, data in files.items():
        (OUT / name).write_bytes(data)
        print(f"{name}: {len(data)} bytes")


if __name__ == "__main__":
    main()
