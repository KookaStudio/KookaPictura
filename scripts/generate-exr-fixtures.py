#!/usr/bin/env python3
"""Generate the OpenEXR test fixtures (#1507, #2067, #2068).

Run through ``python3 scripts/generate-fixtures.py --exr``. The files are
written here from the OpenEXR file layout, with zlib for ZIP, so they do not
depend on the ``exr`` crate the application uses. ImageMagick (the OpenEXR
library) recompresses the 64x48 ``big`` image into the formats that need its
codecs, and writes the ``yc`` luminance/chroma images. The library itself,
through its C interface, decodes those to the references.

Every other image is 16x12. All of them follow ``rgb``; ``alpha`` is the coverage
the colour is premultiplied with.
"""

from __future__ import annotations

import ctypes
import ctypes.util
import struct
import subprocess
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "crates/pictura-codec/tests/fixtures/exr"
W, H = 16, 12
UINT, HALF, FLOAT = 0, 1, 2
NONE, ZIPS, ZIP = 0, 2, 3
LINES = {NONE: 1, ZIPS: 1, ZIP: 16}
SIZE = {UINT: 4, HALF: 2, FLOAT: 4}
CODE = {UINT: "I", HALF: "e", FLOAT: "f"}
TILED, MULTIPART, DEEP = 0x200, 0x1000, 0x800


def rgb(x: int, y: int) -> tuple[float, float, float]:
    """Values below 0 and above 1, all exact in half float."""
    return (x * 0.25, y * 0.125 - 0.25, (x + y) / 16)


def alpha(x: int, _y: int) -> float:
    return (x % 4 + 1) / 4


def colour(channel: int, premultiplied: bool = False):
    if premultiplied:
        return lambda x, y: rgb(x, y)[channel] * alpha(x, y)
    return lambda x, y: rgb(x, y)[channel]


def attribute(name: str, kind: str, data: bytes) -> bytes:
    return name.encode() + b"\0" + kind.encode() + b"\0" + struct.pack("<i", len(data)) + data


def channel_list(channels) -> bytes:
    out = b""
    for name, kind, _, *sampling in channels:
        step = sampling[0] if sampling else 1
        out += name.encode() + b"\0" + struct.pack("<iB3xii", kind, 0, step, step)
    return out + b"\0"


def zipped(raw: bytes) -> bytes:
    data = bytearray(raw[0::2] + raw[1::2])
    for i in range(len(data) - 1, 0, -1):
        data[i] = (data[i] - data[i - 1] + 128) & 0xFF
    packed = zlib.compress(bytes(data), 9)
    return packed if len(packed) < len(raw) else raw


class Part:
    def __init__(self, channels, *, compression=NONE, display=(0, 0, W, H), data=None,
                 tile=None, mip=False, decreasing=False, name=None, chroma=None, aspect=1.0,
                 deep=False):
        self.channels = sorted(channels, key=lambda c: c[0])
        self.compression = compression
        self.display = display
        self.data = data or display
        self.tile, self.mip = tile, mip
        self.decreasing = decreasing
        self.name, self.chroma, self.aspect, self.deep = name, chroma, aspect, deep

    def header(self, multipart: bool, chunks: int) -> bytes:
        def window(r):
            return struct.pack("<4i", r[0], r[1], r[0] + r[2] - 1, r[1] + r[3] - 1)

        out = attribute("channels", "chlist", channel_list(self.channels))
        out += attribute("compression", "compression", bytes([self.compression]))
        out += attribute("dataWindow", "box2i", window(self.data))
        out += attribute("displayWindow", "box2i", window(self.display))
        out += attribute("lineOrder", "lineOrder", bytes([int(self.decreasing)]))
        out += attribute("pixelAspectRatio", "float", struct.pack("<f", self.aspect))
        out += attribute("screenWindowCenter", "v2f", struct.pack("<2f", 0, 0))
        out += attribute("screenWindowWidth", "float", struct.pack("<f", 1))
        if self.chroma:
            out += attribute("chromaticities", "chromaticities", struct.pack("<8f", *self.chroma))
        if self.tile:
            out += attribute("tiles", "tiledesc",
                             struct.pack("<IIB", self.tile, self.tile, int(self.mip)))
        if multipart or self.deep:
            kind = "deepscanline" if self.deep else "tiledimage" if self.tile else "scanlineimage"
            out += attribute("name", "string", (self.name or "part").encode())
            out += attribute("type", "string", kind.encode())
            out += attribute("chunkCount", "int", struct.pack("<i", chunks))
        if self.deep:
            out += attribute("version", "int", struct.pack("<i", 1))
            out += attribute("maxSamplesPerPixel", "int", struct.pack("<i", 1))
        return out + b"\0"

    def block(self, x0, y0, w, h, scale=1) -> bytes:
        """Rows of planar channel runs; samples are taken in data-window space."""
        out = bytearray()
        for y in range(y0, y0 + h):
            for _, kind, value, *sampling in self.channels:
                step = sampling[0] if sampling else 1
                if (self.data[1] + y) % step:
                    continue
                for x in range(x0, x0 + w):
                    if (self.data[0] + x) % step == 0:
                        out += struct.pack("<" + CODE[kind], value(x * scale, y * scale))
        raw = bytes(out)
        return raw if self.compression == NONE else zipped(raw)

    def chunks(self) -> list[bytes]:
        if self.deep:
            return [struct.pack("<iqqq", self.data[1] + y, 0, 0, 0) for y in range(self.data[3])]
        out = []
        width, height = self.data[2:]
        if not self.tile:
            step = LINES[self.compression]
            for y in range(0, height, step):
                data = self.block(0, y, width, min(step, height - y))
                out.append(struct.pack("<ii", self.data[1] + y, len(data)) + data)
            return out
        level = 0
        while True:
            for ty in range((height + self.tile - 1) // self.tile):
                for tx in range((width + self.tile - 1) // self.tile):
                    x, y = tx * self.tile, ty * self.tile
                    data = self.block(x, y, min(self.tile, width - x), min(self.tile, height - y),
                                      1 << level)
                    out.append(struct.pack("<5i", tx, ty, level, level, len(data)) + data)
            if not self.mip or (width, height) == (1, 1):
                return out
            width, height, level = max(1, width // 2), max(1, height // 2), level + 1


def write(name: str, *parts: Part) -> None:
    multipart = len(parts) > 1
    flags = 2 | (MULTIPART if multipart else 0)
    if not multipart and parts[0].tile:
        flags |= TILED
    if any(p.deep for p in parts):
        flags |= DEEP
    chunks = [p.chunks() for p in parts]
    out = struct.pack("<II", 20000630, flags)
    out += b"".join(p.header(multipart, len(c)) for p, c in zip(parts, chunks))
    if multipart:
        out += b"\0"
    at = len(out) + 8 * sum(map(len, chunks))
    body = b""
    for index, (part, blocks) in enumerate(zip(parts, chunks)):
        offsets = [0] * len(blocks)
        order = range(len(blocks))
        for i in reversed(order) if part.decreasing else order:
            offsets[i] = at + len(body)
            body += (struct.pack("<i", index) if multipart else b"") + blocks[i]
        out += struct.pack(f"<{len(offsets)}Q", *offsets)
    (OUT / name).write_bytes(out + body)


def image(kind: int, premultiplied: bool = False, prefix: str = ""):
    out = [(prefix + c, kind, colour(i, premultiplied)) for i, c in enumerate("RGB")]
    return out + [(prefix + "A", kind, alpha)] if premultiplied else out


def scene(x: int, y: int) -> tuple[float, float, float]:
    """A gradient above 1 with neutral, saturated and hard-edged areas."""
    if y >= 28:
        return ((x + 1) / 16,) * 3
    if 16 <= x < 24 and 8 <= y < 17:
        return (4.0, 0.0, 0.0)
    if 31 <= x < 38 and 5 <= y < 20:
        return (0.0, 0.125, 2.0)
    return (0.25 + x / 32, 0.5 + y / 16, 1.5 - x / 64)


def yc(pixel, weights, prefix="", kinds=(HALF, HALF, HALF), coverage=None):
    """Y, RY and BY channels of ``pixel(x, y)``, chroma point-sampled at 2x2."""
    def luma(x, y):
        return sum(w * c for w, c in zip(weights, pixel(x, y)))

    def premultiplied(x, y):
        return luma(x, y) * (coverage(x, y) if coverage else 1)

    out = [(prefix + "Y", kinds[0], premultiplied)]
    for name, index, kind in (("RY", 0, kinds[1]), ("BY", 2, kinds[2])):
        out.append((prefix + name, kind,
                    lambda x, y, i=index: pixel(x, y)[i] / luma(x, y) - 1, 2))
    return out + ([(prefix + "A", kinds[0], coverage)] if coverage else [])


REC709_WEIGHTS = (0.212639, 0.715169, 0.072192)
REC2020 = (0.708, 0.292, 0.17, 0.797, 0.131, 0.046, 0.3127, 0.329)
REC2020_WEIGHTS = (0.262700, 0.677998, 0.059302)


def library():
    """The OpenEXR library. ImageMagick writes luminance/chroma files with it, but
    reads them wrong (7.1.1-47 leaves green uninitialised)."""
    for name in ["OpenEXR", "OpenEXR-3_4", "OpenEXR-3_3", "OpenEXR-3_2", "OpenEXR-3_1"]:
        if found := ctypes.util.find_library(name):
            break
    else:
        raise SystemExit("the OpenEXR library is needed to decode the yc fixtures")
    lib = ctypes.CDLL(found)
    pointer, integer = ctypes.c_void_p, ctypes.c_int
    lib.ImfOpenInputFile.restype = lib.ImfInputHeader.restype = pointer
    lib.ImfOpenInputFile.argtypes = [ctypes.c_char_p]
    lib.ImfInputHeader.argtypes = lib.ImfCloseInputFile.argtypes = [pointer]
    lib.ImfHeaderDataWindow.argtypes = [pointer] + [ctypes.POINTER(integer)] * 4
    lib.ImfInputSetFrameBuffer.argtypes = [pointer, pointer, ctypes.c_size_t, ctypes.c_size_t]
    lib.ImfInputReadPixels.argtypes = [pointer, integer, integer]
    return lib


def write_reference(source: str, layout: str) -> None:
    """Write the library's decode of ``source`` as a plain half RGB(A) file."""
    lib = library()
    file = lib.ImfOpenInputFile(str(OUT / source).encode())
    assert file, source
    box = [ctypes.c_int() for _ in range(4)]
    lib.ImfHeaderDataWindow(lib.ImfInputHeader(file), *map(ctypes.byref, box))
    left, top, right, bottom = (v.value for v in box)
    width, height = right - left + 1, bottom - top + 1
    pixels = (ctypes.c_uint16 * (width * height * 4))()
    base = ctypes.addressof(pixels) - 8 * (left + top * width)
    assert lib.ImfInputSetFrameBuffer(file, base, 1, width)
    assert lib.ImfInputReadPixels(file, top, bottom), source
    lib.ImfCloseInputFile(file)
    values = struct.unpack(f"={width * height * 4}e", bytes(pixels))
    write(source.replace(".exr", "-reference.exr"),
          Part([(c, HALF, lambda x, y, i=i: values[(y * width + x) * 4 + i])
                for i, c in enumerate(layout)], display=(left, top, width, height),
               compression=ZIP))


def luma_chroma() -> None:
    """The OpenEXR library writes a 38-row image as YC in every compression."""
    source = OUT / "scene.exr"
    # PIZ stores a block of the small image raw, being no smaller.
    for width, names in [(50, ["None", "RLE", "ZIPS", "Zip", "Pxr24", "B44", "B44A", "DWAA",
                               "DWAB"]), (210, ["Piz"])]:
        write(source.name, Part([(c, HALF, lambda x, y, i=i: scene(x % 50, y)[i])
                                 for i, c in enumerate("RGB")], display=(0, 0, width, 38)))
        for name in names:
            subprocess.run(["magick", source, "-define", "exr:color-type=YC", "-compress", name,
                            OUT / f"yc-{name.lower()}.exr"], check=True)
    source.unlink()
    for name in ["zip", "piz", "b44", "b44a", "dwaa", "dwab"]:
        write_reference(f"yc-{name}.exr", "RGB")

    write("yc-rec2020.exr", Part(yc(lambda x, y: (1 + x / 16, 1.0, 1.5 - y / 16), REC2020_WEIGHTS,
                                    coverage=alpha), chroma=REC2020, compression=ZIP))
    write_reference("yc-rec2020.exr", "RGBA")

    def hue(x, y):
        level = 0.25 + (x + y) / 16
        return (level, level * 0.5, level * 1.5)

    # Display 15x11 at (0, 0); data 18x14 at (-2, -2), so chroma is 9x7.
    write("yc-window.exr", Part(yc(hue, REC709_WEIGHTS), display=(0, 0, 15, 11),
                                data=(-2, -2, 18, 14), compression=ZIPS))
    write("yc-mixed.exr", Part(yc(hue, REC709_WEIGHTS, kinds=(FLOAT, HALF, FLOAT)),
                               compression=ZIP))
    # The format wants a data window that is a multiple of the sampling.
    write("yc-red-only.exr", Part([c for c in yc(hue, REC709_WEIGHTS) if c[0] != "BY"],
                                  compression=ZIP))
    write("yc-odd.exr", Part(yc(hue, REC709_WEIGHTS), display=(0, 0, 15, 11)))


def layered() -> None:
    """Files that hold several images."""
    def hue(x, y):
        level = 0.25 + (x + y) / 16
        return (level, level * 0.5, level * 1.5)

    # Parts of different sizes, types and channels over a 16x12 display window.
    write("parts.exr",
          Part([("Z", FLOAT, lambda x, y: 9.0)], name="depth"),
          Part(image(HALF, True), name="beauty", compression=ZIP),
          Part(image(FLOAT), name="small", data=(4, 2, 8, 6), tile=5),
          Part([("Y", HALF, colour(0))], name="wide", data=(-2, -1, 20, 14)),
          Part(yc(hue, REC709_WEIGHTS, prefix="glow."), name="light", data=(8, 6, 16, 10),
               compression=ZIPS))
    # The main image sorts between the named layers. N is a vector.
    write("passes.exr",
          Part(image(HALF) + image(FLOAT, True, "Albedo.") + [("spec.Y", HALF, colour(0))]
               + [(f"N.{c}", HALF, colour(i)) for i, c in enumerate("XYZ")]
               + [("Z", FLOAT, lambda x, y: 9.0)], compression=ZIP))
    write("gray-main.exr", Part([("Y", HALF, colour(0))] + image(HALF, prefix="tint.")))
    write("subsampled-part.exr",
          Part(image(HALF), name="beauty"),
          Part([("R", HALF, colour(0)), ("G", HALF, colour(1)), ("B", HALF, colour(2), 2)],
               name="broken"),
          Part(yc(hue, REC709_WEIGHTS), name="odd", data=(0, 0, 15, 11)))
    write("vector-part.exr",
          Part([(c, HALF, colour(i)) for i, c in enumerate("XYZ")], name="normals"),
          Part(image(HALF), name="beauty"))
    write("vector.exr", Part([(c, HALF, colour(i)) for i, c in enumerate("XYZ")]))
    # Only the colour part is too large for a small budget.
    write("gray-parts.exr",
          Part([("Y", HALF, colour(0))], name="main"),
          Part(image(HALF), name="tint", data=(0, 0, 64, 48)),
          Part([("Y", HALF, colour(0))], name="second"))
    # The last block of the hidden part repeats the one before it.
    glow = Part(image(HALF), name="glow")
    write("damaged-part.exr", Part(image(HALF), name="beauty"), glow)
    data = bytearray((OUT / "damaged-part.exr").read_bytes())
    last = len(data) - len(glow.chunks()[-1])
    data[last:last + 4] = struct.pack("<i", H - 2)
    (OUT / "damaged-part.exr").write_bytes(data)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    write("rgb-half.exr", Part(image(HALF)))
    write("rgb-float-zip.exr", Part(image(FLOAT), compression=ZIP, aspect=2.0))
    write("rgb-half-zips.exr", Part(image(HALF), compression=ZIPS, decreasing=True))
    write("rgba-float.exr", Part(image(FLOAT, True), compression=ZIP))
    write("rgba-opaque.exr", Part(image(HALF) + [("A", HALF, lambda x, y: 1.0)]))
    write("gray-half.exr", Part([("Y", HALF, colour(0))]))
    write("mixed.exr", Part([("R", UINT, lambda x, y: x), ("B", FLOAT, colour(2)),
                             ("Z", FLOAT, lambda x, y: 9.0)]))
    write("rec2020.exr", Part(image(HALF), chroma=(0.708, 0.292, 0.17, 0.797, 0.131, 0.046,
                                                   0.3127, 0.329)))
    write("tiled.exr", Part(image(HALF), compression=ZIPS, tile=5))
    write("mipmap.exr", Part(image(HALF), tile=8, mip=True))
    # Display 16x12 at (10, 20); data 8x6 at (14, 22), so the layer sits at (4, 2).
    write("window.exr", Part(image(HALF), display=(10, 20, W, H), data=(14, 22, 8, 6)))
    # The data window is larger than the display window on every side.
    write("overscan.exr", Part(image(HALF), display=(2, 1, 8, 6), data=(0, 0, W, H)))
    special = [float("nan"), float("inf"), float("-inf"), 0.5]
    write("nonfinite.exr", Part([(c, FLOAT, lambda x, y: special[x % 4]) for c in "RGB"]))
    write("multipart.exr",
          Part([("Z", FLOAT, lambda x, y: 9.0)], name="depth"),
          Part(image(HALF, True) + [("N.X", HALF, lambda x, y: 0.0)], name="beauty",
               compression=ZIP))
    write("layers.exr", Part(image(HALF, prefix="diffuse.") + image(HALF, prefix="spec.")))
    write("depth.exr", Part([("Z", FLOAT, lambda x, y: 9.0)]))
    write("subsampled-rgb.exr", Part([("R", HALF, colour(0)), ("G", HALF, colour(1)),
                                      ("B", HALF, colour(2), 2)]))
    # A named luminance/chroma layer at full resolution.
    write("chroma-layer.exr", Part([(f"beauty.{c}", HALF, colour(i))
                                    for i, c in enumerate(["Y", "RY", "BY"])]))
    write("deep.exr", Part([("Z", FLOAT, lambda x, y: 9.0)], deep=True))
    # Large enough that every codec beats the raw block it falls back to.
    big = OUT / "big.exr"
    write(big.name, Part(image(HALF), display=(0, 0, 64, 48)))
    for name in ["RLE", "Piz", "Pxr24", "B44", "DWAA"]:
        subprocess.run(["magick", big, "-compress", name, OUT / f"big-{name.lower()}.exr"],
                       check=True)
    big.unlink()
    luma_chroma()
    layered()


if __name__ == "__main__":
    main()
