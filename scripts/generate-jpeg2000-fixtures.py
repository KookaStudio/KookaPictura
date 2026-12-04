#!/usr/bin/env python3
"""Generate deterministic JPEG 2000 fixtures using the OpenJPEG command-line encoder.

Run via `python3 scripts/generate-fixtures.py --jpeg2000`. LittleCMS generates
an independent Gray ICC; JP2 channel-definition and palette boxes are authored
from the explicit formulas below because opj_compress does not emit them.
"""

from __future__ import annotations

import ctypes
import struct
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "crates/pictura-codec/tests/fixtures/jpeg2000"


def box(kind: bytes, body: bytes) -> bytes:
    return struct.pack(">I4s", len(body) + 8, kind) + body


def boxes(data: bytes):
    at = 0
    while at < len(data):
        length, kind = struct.unpack_from(">I4s", data, at)
        if length < 8 or at + length > len(data):
            raise ValueError("bad fixture box")
        yield kind, data[at + 8 : at + length]
        at += length


def cdef(color_channels: int) -> bytes:
    rows = [(i, 0, i + 1) for i in range(color_channels)]
    rows.append((color_channels, 1, 0))
    return box(b"cdef", struct.pack(">H", len(rows)) + b"".join(struct.pack(">HHH", *r) for r in rows))


def rewrite_header(data: bytes, *, color: bytes | None = None, extra: bytes = b"") -> bytes:
    out = bytearray()
    for kind, body in boxes(data):
        if kind == b"jp2h":
            children = bytearray()
            for child, payload in boxes(body):
                if child == b"colr" and color is not None:
                    children += box(b"colr", color)
                elif child != b"cdef":
                    children += box(child, payload)
            body = bytes(children) + extra
        out += box(kind, body)
    return bytes(out)


def gray_icc() -> bytes:
    lib = ctypes.CDLL("liblcms2.so.2")
    ptr = ctypes.c_void_p
    lib.cmsD50_xyY.restype = ptr
    lib.cmsBuildGamma.argtypes, lib.cmsBuildGamma.restype = [ptr, ctypes.c_double], ptr
    lib.cmsCreateGrayProfile.argtypes, lib.cmsCreateGrayProfile.restype = [ptr, ptr], ptr
    lib.cmsSaveProfileToMem.argtypes = [ptr, ptr, ctypes.POINTER(ctypes.c_uint32)]
    lib.cmsSaveProfileToMem.restype = ctypes.c_int
    lib.cmsCloseProfile.argtypes = [ptr]
    lib.cmsFreeToneCurve.argtypes = [ptr]
    curve = lib.cmsBuildGamma(None, 2.2)
    profile = lib.cmsCreateGrayProfile(lib.cmsD50_xyY(), curve)
    size = ctypes.c_uint32()
    if not curve or not profile or not lib.cmsSaveProfileToMem(profile, None, ctypes.byref(size)):
        raise RuntimeError("could not generate Gray ICC")
    buf = ctypes.create_string_buffer(size.value)
    if not lib.cmsSaveProfileToMem(profile, buf, ctypes.byref(size)):
        raise RuntimeError("could not serialize Gray ICC")
    lib.cmsCloseProfile(profile)
    lib.cmsFreeToneCurve(curve)
    result = bytearray(buf.raw[: size.value])
    result[24:36] = struct.pack(">6H", 2000, 1, 1, 0, 0, 0)
    result[84:100] = bytes(16)
    return bytes(result)


def pam(channels: int) -> bytes:
    tuples = {2: b"GRAYSCALE_ALPHA", 4: b"RGB_ALPHA"}
    header = b"P7\nWIDTH 8\nHEIGHT 8\nDEPTH %d\nMAXVAL 65535\nTUPLTYPE %s\nENDHDR\n" % (channels, tuples[channels])
    values = []
    for i in range(64):
        base = (123 + i * 977) & 65535
        values.extend((base, (base + 1) & 65535) if channels == 2 else
                      (base, (base + 257) & 65535, (base + 911) & 65535, (base + 1) & 65535))
    return header + b"".join(struct.pack(">H", value) for value in values)


def palette_box(entries: int, bits: int) -> bytes:
    max_value = (1 << bits) - 1
    header = struct.pack(">HB", entries, 4) + bytes([bits - 1] * 4)
    values = bytearray()
    for i in range(entries):
        for value in ((i * 123 + 7) & max_value, (i * 311 + 9) & max_value,
                      (i * 719 + 11) & max_value, (i * 401 + 13) & max_value):
            values += value.to_bytes(bits // 8, "big")
    return box(b"pclr", header + values)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        def compress(name: str, data: bytes, extension: str, target: str) -> bytes:
            src, dst = tmp / (name + extension), tmp / (name + ".jp2")
            src.write_bytes(data)
            subprocess.run(["opj_compress", "-i", str(src), "-o", str(dst), "-n", "1"], check=True, stdout=subprocess.DEVNULL)
            data = dst.read_bytes()
            (OUT / target).write_bytes(data)
            return data

        gray = compress("gray-alpha16", pam(2), ".pam", "gray-alpha16.jp2")
        rgba = compress("rgba16", pam(4), ".pam", "rgba16.jp2")
        gray = rewrite_header(gray, extra=cdef(1))
        rgba = rewrite_header(rgba, extra=cdef(3))
        (OUT / "gray-alpha16.jp2").write_bytes(gray)
        (OUT / "rgba16.jp2").write_bytes(rgba)
        hidden = bytearray(pam(4))
        start = hidden.index(b"ENDHDR\n") + len(b"ENDHDR\n")
        hidden[start + 6:start + 8] = b"\0\0"
        data = compress("rgba16-hidden", bytes(hidden), ".pam", "rgba16-hidden.jp2")
        (OUT / "rgba16-hidden.jp2").write_bytes(rewrite_header(data, extra=cdef(3)))
        for name, channels in (("gray16", 1), ("rgb16", 3)):
            header = b"P5\n8 8\n65535\n" if channels == 1 else b"P6\n8 8\n65535\n"
            values = [((123 + i * 977 + c * 257) & 65535) for i in range(64) for c in range(channels)]
            data = header + b"".join(struct.pack(">H", v) for v in values)
            src, dst = tmp / (name + ".pnm"), tmp / (name + ".j2k")
            src.write_bytes(data)
            subprocess.run(["opj_compress", "-i", str(src), "-o", str(dst), "-n", "1"], check=True, stdout=subprocess.DEVNULL)
            (OUT / (name + ".j2k")).write_bytes(dst.read_bytes())
        profile_gray = gray_icc()
        profile_rgb = (OUT.parent / "psd_icc_rgb.icc").read_bytes()
        (OUT / "gray-alpha16-icc.jp2").write_bytes(rewrite_header(gray, color=b"\x02\0\0" + profile_gray, extra=cdef(1)))
        (OUT / "rgba16-icc.jp2").write_bytes(rewrite_header(rgba, color=b"\x02\0\0" + profile_rgb, extra=cdef(3)))
        for entries, bits in ((16, 8), (300, 16)):
            indices = [i % entries if entries == 16 else 256 + i % 44 for i in range(64)]
            maxval = 255 if entries == 16 else 65535
            raw = b"P5\n8 8\n%d\n" % maxval + b"".join(v.to_bytes(1 if maxval == 255 else 2, "big") for v in indices)
            data = compress("indexed" + str(entries), raw, ".pgm", "indexed-temp.jp2")
            cmap = box(b"cmap", b"".join(struct.pack(">HBB", 0, 1, c) for c in range(4)))
            extra = palette_box(entries, bits) + cmap + cdef(3)
            data = rewrite_header(data, color=b"\x01\0\0" + struct.pack(">I", 16), extra=extra)
            (OUT / ("indexed%d.jp2" % entries)).write_bytes(data)
        (OUT / "indexed-temp.jp2").unlink()
        extended = (OUT / "indexed300.jp2").read_bytes()
        (OUT / "indexed300-icc.jp2").write_bytes(rewrite_header(extended, color=b"\x02\0\0" + profile_rgb, extra=cdef(3)))
        samples = b"".join(struct.pack(">HH", i % 16, 123 + i * 977) for i in range(64))
        source = b"P7\nWIDTH 8\nHEIGHT 8\nDEPTH 2\nMAXVAL 65535\nTUPLTYPE GRAYSCALE_ALPHA\nENDHDR\n" + samples
        data = compress("indexed-mixed-alpha", source, ".pam", "indexed-mixed-alpha.jp2")
        cmap = box(b"cmap", b"".join(struct.pack(">HBB", 0, 1, c) for c in range(3)) + struct.pack(">HBB", 1, 0, 0))
        extra = palette_box(16, 8) + cmap + cdef(3)
        (OUT / "indexed-mixed-alpha.jp2").write_bytes(rewrite_header(data, color=b"\x01\0\0" + struct.pack(">I", 16), extra=extra))


if __name__ == "__main__":
    main()
