#!/usr/bin/env python3
"""Fit colour matrices for Panasonic RW2 (#1542), Canon CR3 (#1574) and
Fujifilm RAF (#1473) bodies from their own camera JPEGs.

No openly licensed spectral sensitivities exist for most of these bodies, so by
owner decision each body's matrices are fitted from one sample raw file: the
3 x 3 map from white-balanced camera RGB to linear sRGB that best reproduces
the JPEG the camera rendered and embedded in the same file (an RW2's
`JpgFromRaw`, a CR3's full-size JPEG track, a RAF's JPEG section). That JPEG
carries the camera maker's own colour rendering (its saturation and hue
choices included), so the result is approximate, not a colorimetric
calibration. No Adobe, dcraw or
LibRaw matrix is used.

The matrix (rows constrained so camera white maps to sRGB white) is fitted by
least squares on the chromaticities of unclipped blocks, in linear light, so
exposure and the JPEG's tone curve drop out; the worst-fitting blocks are
trimmed and the rest refitted.

The DNG-style `ColorMatrix` pair comes from the body's own white-balance
presets, read from the same file: the camera-to-XYZ map under a preset's light
is `Bradford(D65 -> light) * sRGB-to-XYZ * M * diag(1 / preset neutral)`
(a von Kries change of white in camera space), inverted and scaled like
`gen-camera-matrices.py` scales its matrices. The daylight preset (D55, else
Fine Weather) and the tungsten preset make the pair; a body without a tungsten
preset gets the daylight matrix alone. Canon records each preset with its own
temperature (Daylight 5200 K, Cloudy 6000 K, Tungsten 3200 K), so its D55
neutral is interpolated in mired between Daylight and Cloudy, and Tungsten is
ISO studio tungsten (code 24). A pair whose lights the colour stage would not
read back (its as-shot solve, within 2 %) keeps the daylight matrix alone.

A RAF records two presets, under EXIF lights Standard A (code 17) and D65
(code 21), in its raw directory's `0xF00C`; they make its pair. A RAF whose
sensor section is plain words (SuperCCD and older EXR bodies, #1621) has no
raw directory: its directory records `0x2100` (Fine Weather, code 9) and
`0x2400` (Tungsten, code 3), green, red, green, blue, make the pair. A RAF
is fitted only when its JPEG is Fujifilm's standard rendering, Provia /
Standard at normal saturation (#1622): a film simulation's look would
otherwise become the body's default raw colour.

Regenerate (samples from https://raw.pixls.us/data/Panasonic/,
https://raw.pixls.us/data/Canon/ and https://raw.pixls.us/data/Fujifilm/,
one directory per body, and for the EOS R1, R3, R6 Mark III and PowerShot
V1 (#1579) files from
https://www.dpreview.com/sample-galleries/, and for the Fujifilm X20, S2 Pro,
S5000 and X-T2 (#1739) files from https://www.rawsamples.ch/ and
https://www.raw-files.com/, and for the EOS 1100D (#1865) an owner-supplied
file; the file names and SHA-256 sums
used are in the output):
  cargo build --release -p pictura-codec --example raw_jpeg_blocks
  python3 scripts/fit-camera-jpeg-matrices.py SAMPLES_DIR \\
      target/release/examples/raw_jpeg_blocks
  python3 scripts/gen-camera-matrices.py rawtoaces-data CIE_std_illum_D65.csv
"""

from __future__ import annotations

import hashlib
import json
import math
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

OUT = Path(__file__).resolve().parent / "camera-jpeg-fits.json"

COLS, ROWS = 32, 24
MARGIN = 0.08
ITERATIONS = 4
TRIM = 0.15

# Acceptance: enough usable blocks, enough colour in the scene to constrain
# the matrix, and a close enough reproduction of the camera's own rendering.
MIN_BLOCKS = 60
MIN_CHROMA_SPREAD = 6.0
MAX_MEDIAN_DE = 4.0

# Samples that pass the limits above but whose fit was judged unsound by
# review, by SHA-256. A global conditioning limit would strip shipped
# small-sensor fits (the F770EXR's and SL1000's are worse), so this is per
# sample.
REVIEW_REJECTED = {
    # EOS Rebel T3 IMG_0294 (raw.pixls.us): its D55 matrix has a 2-norm
    # condition number of 12.8 from a barely colourful scene (#1865).
    "8106f288e22ca0510b2ebe36e58833afbf847db92e9e1ec6f651605bac0beb24": "ill-conditioned matrix from a narrow scene",
    # The 550D, 60D and Rebel T5 fits each reproduce their own scene but miss
    # the other 18 MP samples' JPEGs by 3 to 20 dE median; the 600D's spectral
    # matrices (same sensor) fit all of them within 2 to 5, so these bodies
    # take it as a proxy in gen-camera-matrices.py (#1865).
    "f390e0ba566f0be9af2d8e7f955b815996630c0c3cb13fcfb95d98baec1890f6": "same-sensor 600D spectral matrices generalize better",
    "865236ece3bf1f2f19a15001a8f0f99badf71e34b9eed1fead04d15daf87a154": "same-sensor 600D spectral matrices generalize better",
    "4f71c1416037d2212cc4847e978bffe874afc0f653260386e96dff704ca8bf51": "same-sensor 600D spectral matrices generalize better",
}

SRGB_TO_XYZ = [
    [0.4124564, 0.3575761, 0.1804375],
    [0.2126729, 0.7151522, 0.0721750],
    [0.0193339, 0.1191920, 0.9503041],
]
D65_XY = (0.31271, 0.32902)
BRADFORD = [
    [0.8951, 0.2664, -0.1614],
    [-0.7502, 1.7135, 0.0367],
    [0.0389, -0.0685, 1.0296],
]

# Exif model names one camera is also sold under, with their source: these
# share the body's fit.
SAME_CAMERA = {
    # Panasonic's regional names of one compact (DMC-ZS100 in the Americas).
    "DMC-ZS100": ["DMC-TZ100", "DMC-TZ101", "DMC-TZ110"],
    # The GM1S is the GM1 sold with another kit.
    "DMC-GM1S": ["DMC-GM1"],
    # Canon's regional names (ExifTool's Canon model ID table pairs them).
    "Canon EOS M50": ["Canon EOS Kiss M"],
    "Canon EOS M50m2": ["Canon EOS Kiss M2"],
    "Canon EOS 850D": ["Canon EOS Rebel T8i", "Canon EOS Kiss X10i"],
    "Canon EOS 550D": ["Canon EOS Rebel T2i", "Canon EOS Kiss X4"],
    "Canon EOS REBEL T5": ["Canon EOS 1200D", "Canon EOS Kiss X70"],
    "Canon EOS REBEL T3": ["Canon EOS 1100D", "Canon EOS Kiss X50"],
    # Fujifilm's regional names of one camera (#1622).
    "FinePix S5600": ["FinePix S5200"],
    "FinePix S6500fd": ["FinePix S6000fd"],
    "FinePix HS33EXR": ["FinePix HS30EXR"],
}

# EXIF LightSource codes the presets carry, best first.
DAYLIGHT = (20, 9, 1)
TUNGSTEN = (3, 24)
TEMPERATURE = {1: 5500.0, 9: 5500.0, 20: 5503.0, 3: 2850.0, 24: 3200.0, 17: 2856.0, 21: 6504.0}
# A RAF's presets: D65, then Standard A; Fine Weather and Tungsten from the
# directory records of a RAF without a raw directory.
RAF_DAYLIGHT, RAF_TUNGSTEN = (21, 9), (17, 3)

RAW_MAGIC = b"IIU\0"
TAG_MAKE, TAG_MODEL = 0x010F, 0x0110
TAG_WB_INFO, TAG_WB_INFO2 = 0x0013, 0x0027
TAG_JPG_FROM_RAW = 0x002E
TYPE_SIZE = {1: 1, 2: 1, 3: 2, 4: 4, 7: 1, 13: 4}


def mat_mul(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(3)) for c in range(3)] for r in range(3)]


def mat_vec(m, v):
    return [sum(m[r][k] * v[k] for k in range(3)) for r in range(3)]


def invert(m):
    a, b, c = m[0]
    d, e, f = m[1]
    g, h, i = m[2]
    det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g)
    if abs(det) < 1e-12:
        raise ValueError("singular matrix")
    return [
        [(e * i - f * h) / det, (c * h - b * i) / det, (b * f - c * e) / det],
        [(f * g - d * i) / det, (a * i - c * g) / det, (c * d - a * f) / det],
        [(d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det],
    ]


def diag(v):
    return [[v[0], 0, 0], [0, v[1], 0], [0, 0, v[2]]]


def xy_to_xyz(xy):
    x, y = xy
    return [x / y, 1.0, (1 - x - y) / y]


def white_xy(temperature: float):
    """CIE daylight locus at 4000 K and above, else the Planckian locus (Kim
    et al. 2002 cubic fit)."""
    t = temperature
    if t >= 4000:
        x = (
            -4.6070e9 / t**3 + 2.9678e6 / t**2 + 0.09911e3 / t + 0.244063
            if t <= 7000
            else -2.0064e9 / t**3 + 1.9018e6 / t**2 + 0.24748e3 / t + 0.237040
        )
        return x, -3.000 * x * x + 2.870 * x - 0.275
    x = -0.2661239e9 / t**3 - 0.2343589e6 / t**2 + 0.8776956e3 / t + 0.179910
    if t <= 2222:
        y = -1.1063814 * x**3 - 1.34811020 * x**2 + 2.18555832 * x - 0.20219683
    else:
        y = -0.9549476 * x**3 - 1.37418593 * x**2 + 2.09137015 * x - 0.16748867
    return x, y


def bradford(src_xy, dst_xy):
    inv = invert(BRADFORD)
    s = mat_vec(BRADFORD, xy_to_xyz(src_xy))
    d = mat_vec(BRADFORD, xy_to_xyz(dst_xy))
    return mat_mul(inv, mat_mul(diag([d[i] / s[i] for i in range(3)]), BRADFORD))


# --- RW2 container --------------------------------------------------------


def read_ifd0(data: bytes) -> dict:
    """IFD0's entries as tag -> (type, count, value bytes)."""
    if not data.startswith(RAW_MAGIC):
        raise ValueError("not a Panasonic raw file")
    return ifd_entries(data, "<")


def ifd_entries(data: bytes, order: str) -> dict:
    """The first IFD's entries of a TIFF-shaped block, offsets from its start."""
    (at,) = struct.unpack_from(order + "I", data, 4)
    return ifd_at(data, order, at)


def ifd_at(data: bytes, order: str, at: int) -> dict:
    """The entries of the IFD at `at` as tag -> (type, count, value bytes,
    value offset or None when inline)."""
    (n,) = struct.unpack_from(order + "H", data, at)
    tags = {}
    for i in range(n):
        tag, typ, count, inline = struct.unpack_from(order + "HHI4s", data, at + 2 + 12 * i)
        size = TYPE_SIZE.get(typ, 1) * count
        if size <= 4:
            value, off = inline[:size], None
        else:
            (off,) = struct.unpack(order + "I", inline)
            value = data[off : off + size]
        tags[tag] = (typ, count, value, off)
    return tags


def ascii_tag(tags: dict, tag: int) -> str:
    return tags[tag][2].split(b"\0")[0].decode("ascii").strip()


def presets(tags: dict) -> dict:
    """White-balance presets as LightSource code -> camera neutral (G = 1)."""
    out = {}
    if TAG_WB_INFO2 in tags:
        words = struct.unpack(f"<{len(tags[TAG_WB_INFO2][2]) // 2}H", tags[TAG_WB_INFO2][2])
        for i in range(min(words[0], (len(words) - 1) // 4)):
            code, r, g, b = words[1 + 4 * i : 5 + 4 * i]
            if r and g and b:
                out.setdefault(code, [g / r, 1.0, g / b])
    elif TAG_WB_INFO in tags:
        # Red and blue levels against a green of 256.
        words = struct.unpack(f"<{len(tags[TAG_WB_INFO][2]) // 2}H", tags[TAG_WB_INFO][2])
        for i in range(min(words[0], (len(words) - 1) // 3)):
            code, r, b = words[1 + 3 * i : 4 + 3 * i]
            if r and b:
                out.setdefault(code, [256 / r, 1.0, 256 / b])
    return out


def rw2_meta(data: bytes):
    tags = read_ifd0(data)
    jpeg = tags[TAG_JPG_FROM_RAW][2] if TAG_JPG_FROM_RAW in tags else None
    return ascii_tag(tags, TAG_MAKE), ascii_tag(tags, TAG_MODEL), jpeg, presets(tags)


# --- CR3 container --------------------------------------------------------

CR3_MAGIC = b"ftypcrx "
CANON_UUID = bytes.fromhex("85c0b687820f11e08111f4ce462b6a48")
TAG_MAKER_NOTE, TAG_COLOR_DATA = 0x927C, 0x4001
# ColorData version (entry 0, unsigned) -> word index of
# WB_RGGBLevelsDaylight and the length of each preset's record. Shade, Cloudy
# and Tungsten follow it, each four levels, the record's other words, and last
# the temperature Canon records (ExifTool's Canon ColorData8-12 tables;
# versions 66 and 67, the R6 Mark III's and R8 Mark II's, have version 64's
# layout on the samples). Version -4 (the CR2 PowerShot G1 X Mark III's)
# records the camera's own estimate of each preset's temperature (Daylight
# 5405 K, Tungsten 3037 K on the samples), not the nominal one.
CANON_DAYLIGHT = {v: (136, 5) for v in (16, 17, 18, 19)}
CANON_DAYLIGHT |= {32: (150, 5), 33: (150, 5), 34: (205, 5), 48: (205, 5)}
CANON_DAYLIGHT |= {v: (110, 5) for v in (64, 65, 66, 67)}
CANON_DAYLIGHT |= {0x10000 - 4: (103, 8)}
# Versions 7 and 9 (the 550D's, the 60D's and the 1100D's) are ExifTool's
# ColorData4 layout. Version 10 names two layouts, told apart by length:
# 1273 or 1275 words (the 600D's and the 1200D's) is ColorData6 (#1865).
CANON_DAYLIGHT |= {7: (83, 5), 9: (83, 5)}
CANON_DAYLIGHT_BY_LENGTH = {(10, 1273): (103, 5), (10, 1275): (103, 5)}
D55 = 5503.0


def boxes(data: bytes, start: int, end: int):
    """(name, content start, content end) of the ISO media boxes in a range."""
    at = start
    while at + 8 <= end:
        size, name = struct.unpack_from(">I4s", data, at)
        head = 8
        if size == 1:
            (size,) = struct.unpack_from(">Q", data, at + 8)
            head = 16
        elif size == 0:
            size = end - at
        if size < head or at + size > end:
            raise ValueError("bad box size")
        yield name, at + head, at + size
        at += size


def box(data: bytes, span, name: bytes):
    return next(((s, e) for n, s, e in boxes(data, *span) if n == name), None)


def first_sample(data: bytes, trak) -> bytes:
    stbl = box(data, box(data, box(data, trak, b"mdia"), b"minf"), b"stbl")
    stsz, co64 = box(data, stbl, b"stsz"), box(data, stbl, b"co64")
    (size,) = struct.unpack_from(">I", data, stsz[0] + 4)
    if size == 0:
        (size,) = struct.unpack_from(">I", data, stsz[0] + 12)
    (offset,) = struct.unpack_from(">Q", data, co64[0] + 8)
    return data[offset : offset + size]


def ctmd_notes(sample: bytes):
    """Maker notes in a CTMD sample: records of a size and a type, those of
    types 7 to 9 holding tagged TIFF blocks."""
    at = 0
    while at + 6 < len(sample):
        size, kind = struct.unpack_from("<IH", sample, at)
        if size == 0 or at + size > len(sample):
            return
        inner = at + 12
        while 7 <= kind <= 9 and inner + 8 < at + size:
            length, tag = struct.unpack_from("<II", sample, inner)
            if length < 8:
                break
            if tag == TAG_MAKER_NOTE:
                yield sample[inner + 8 : inner + length]
            inner += length
        at += size


def tiff_tags(block: bytes) -> dict:
    return ifd_entries(block, "<" if block[:2] == b"II" else ">")


def canon_presets(color_data: bytes) -> dict:
    """D55 (code 20), interpolated in mired between the Daylight and Cloudy
    presets, and Tungsten (code 24) when Canon recorded it at 3200 K."""
    words = struct.unpack(f"<{len(color_data) // 2}H", color_data)
    at, stride = CANON_DAYLIGHT_BY_LENGTH.get(
        (words[0], len(words)), CANON_DAYLIGHT.get(words[0], (None, 0))
    )
    if at is None or at + 4 * stride > len(words):
        return {}

    def level(i):
        r, g1, g2, b = words[i : i + 4]
        kelvin = words[i + stride - 1]
        g = (g1 + g2) / 2
        return ([g / r, 1.0, g / b], kelvin) if r and b and kelvin else (None, kelvin)

    (day, t_day), (cloudy, t_cloudy), (tungsten, t_tungsten) = (
        level(at),
        level(at + 2 * stride),
        level(at + 3 * stride),
    )
    out = {}
    if day and cloudy and t_day < D55 < t_cloudy:
        f = (1 / t_day - 1 / D55) / (1 / t_day - 1 / t_cloudy)
        out[20] = [d + f * (c - d) for d, c in zip(day, cloudy)]
    if tungsten and t_tungsten == 3200:
        out[24] = tungsten
    return out


def cr3_meta(data: bytes):
    moov = box(data, (0, len(data)), b"moov")
    ifd0, samples = {}, []
    for name, start, end in boxes(data, *moov):
        if name == b"uuid" and data[start : start + 16] == CANON_UUID:
            cmt1 = box(data, (start + 16, end), b"CMT1")
            ifd0 = tiff_tags(data[cmt1[0] : cmt1[1]])
        elif name == b"trak":
            samples.append(first_sample(data, (start, end)))
    jpegs = [s for s in samples if s.startswith(b"\xff\xd8")]
    jpeg = max(jpegs, key=len) if jpegs else None
    found = {}
    for note in (n for s in samples for n in ctmd_notes(s)):
        tags = tiff_tags(note)
        if TAG_COLOR_DATA in tags:
            found = canon_presets(tags[TAG_COLOR_DATA][2])
            break
    return ascii_tag(ifd0, TAG_MAKE), ascii_tag(ifd0, TAG_MODEL), jpeg, found


# --- CR2 container --------------------------------------------------------

TAG_STRIP_OFFSETS, TAG_STRIP_BYTE_COUNTS, TAG_EXIF_IFD = 0x0111, 0x0117, 0x8769


def is_cr2(data: bytes) -> bool:
    return data[:4] == b"II*\0" and data[8:10] == b"CR" and data[10] == 2


def cr2_meta(data: bytes):
    """IFD0's strip is the full-size camera JPEG; the Exif maker note, whose
    offsets count from the file's start, holds the colour data."""
    ifd0 = ifd_entries(data, "<")

    def long(tags, tag):
        return struct.unpack("<I", tags[tag][2][:4])[0]

    start, size = long(ifd0, TAG_STRIP_OFFSETS), long(ifd0, TAG_STRIP_BYTE_COUNTS)
    jpeg = data[start : start + size]
    exif = ifd_at(data, "<", long(ifd0, TAG_EXIF_IFD))
    note = ifd_at(data, "<", exif[TAG_MAKER_NOTE][3])
    found = canon_presets(note[TAG_COLOR_DATA][2]) if TAG_COLOR_DATA in note else {}
    return (
        ascii_tag(ifd0, TAG_MAKE),
        ascii_tag(ifd0, TAG_MODEL),
        jpeg if jpeg.startswith(b"\xff\xd8") else None,
        found,
    )


# --- RAF container --------------------------------------------------------

RAF_MAGIC = b"FUJIFILMCCD-RAW "
TAG_RAF_RAW_IFD, TAG_RAF_WB_PRESETS = 0xF000, 0xF00C
# Directory records of (green, red, green, blue) preset levels, by EXIF light.
RAF_RECORD_PRESETS = {0x2100: 9, 0x2400: 3}


def raf_wb_correction(model: str):
    """LibRaw's red and blue factors for the white-balance levels some
    bodies record (its as-shot levels and presets alike), matched on the
    model name as LibRaw matches it; the reader corrects the as-shot
    neutral the same way."""
    if any(m in model for m in ("S2Pro", "S20Pro", "F700", "S5000", "S7000")):
        return 10.0 / 17.0 / 0.652941, 2.0 / 3.0 / (3.0 / 4.0 + 1.0 / 300.0)
    if "DBP" in model or "DX-2000" in model:
        return 0.7632653061, 0.8591549296
    return 1.0, 1.0


def jpeg_exif(jpeg: bytes) -> bytes:
    """The TIFF of a JPEG's `Exif` APP1 segment."""
    at = 2
    while jpeg[at] == 0xFF and jpeg[at + 1] != 0xDA:
        (length,) = struct.unpack_from(">H", jpeg, at + 2)
        payload = jpeg[at + 4 : at + 2 + length]
        if jpeg[at + 1] == 0xE1 and payload.startswith(b"Exif\0\0"):
            return payload[6:]
        at += 2 + length
    raise ValueError("no Exif segment")


TAG_FUJI_SATURATION, TAG_FUJI_FILM_MODE = 0x1003, 0x1401


def raf_film_rendering(jpeg: bytes):
    """Why a RAF's camera JPEG is not Fujifilm's standard rendering, or None.
    The JPEG Exif's maker note (`FUJIFILM`, then the offset of a
    little-endian IFD, offsets counted from the note's start) records the
    film simulation (`0x1401`, 0 for Provia / Standard) and the saturation
    (`0x1003`, 0 for normal); a body that records neither renders as
    standard. By owner decision (#1622) only that rendering is fitted."""
    exif = jpeg_exif(jpeg)
    order = "<" if exif[:2] == b"II" else ">"
    ifd0 = ifd_entries(exif, order)
    if TAG_EXIF_IFD not in ifd0:
        return None
    (at,) = struct.unpack(order + "I", ifd0[TAG_EXIF_IFD][2][:4])
    exif_ifd = ifd_at(exif, order, at)
    note = exif_ifd.get(TAG_MAKER_NOTE, (0, 0, b"", None))[2]
    if not note.startswith(b"FUJIFILM"):
        return None
    tags = ifd_at(note, "<", struct.unpack_from("<I", note, 8)[0])

    def short(tag):
        return struct.unpack("<H", tags[tag][2][:2])[0] if tag in tags else 0

    film, saturation = short(TAG_FUJI_FILM_MODE), short(TAG_FUJI_SATURATION)
    if film:
        return f"film simulation 0x{film:X}, not Provia / Standard"
    if saturation:
        return f"saturation 0x{saturation:X}, not normal"
    return None


def raf_records(data: bytes) -> dict:
    """The big-endian directory the header names at 0x5C: tag -> value."""
    start, _ = struct.unpack_from(">II", data, 0x5C)
    (count,) = struct.unpack_from(">I", data, start)
    out, at = {}, start + 4
    for _ in range(count):
        tag, size = struct.unpack_from(">HH", data, at)
        out[tag] = data[at + 4 : at + 4 + size]
        at += 4 + size
    return out


def raf_meta(data: bytes):
    """The big-endian header names the JPEG and sensor sections; the sensor
    section is a TIFF whose entry 0xF000 points at the raw directory, or, in
    SuperCCD and older EXR bodies, plain words."""

    def section(at):
        start, size = struct.unpack_from(">II", data, at)
        return data[start : start + size]

    jpeg = section(0x54)
    exif = jpeg_exif(jpeg)
    ifd0 = ifd_entries(exif, "<" if exif[:2] == b"II" else ">")
    sensor = section(0x64)
    found = {}
    if sensor[:2] not in (b"II", b"MM"):
        records = raf_records(data)
        cr, cb = raf_wb_correction(ascii_tag(ifd0, TAG_MODEL) or "")
        for tag, code in RAF_RECORD_PRESETS.items():
            if len(records.get(tag, b"")) >= 8:
                g, r, _, b = struct.unpack_from(">4H", records[tag])
                r, b = int(r * cr), int(b * cb)
                if g and r and b:
                    found[code] = [g / r, 1.0, g / b]
        return ascii_tag(ifd0, TAG_MAKE), ascii_tag(ifd0, TAG_MODEL), jpeg, found
    order = "<" if sensor[:2] == b"II" else ">"
    (raw_at,) = struct.unpack(order + "I", ifd_entries(sensor, order)[TAG_RAF_RAW_IFD][2])
    raw = ifd_at(sensor, order, raw_at)
    if TAG_RAF_WB_PRESETS in raw:
        levels = raw[TAG_RAF_WB_PRESETS][2]
        words = struct.unpack(order + f"{len(levels) // 4}I", levels)
        for i in range(len(words) // 4):
            g, r, b, code = words[4 * i : 4 * i + 4]
            if g and r and b:
                found.setdefault(code, [g / r, 1.0, g / b])
    return ascii_tag(ifd0, TAG_MAKE), ascii_tag(ifd0, TAG_MODEL), jpeg, found


# --- fit ------------------------------------------------------------------


def blocks(raw: Path, jpeg: bytes, tool: str):
    with tempfile.NamedTemporaryFile(suffix=".jpg") as f:
        f.write(jpeg)
        f.flush()
        run = subprocess.run(
            [tool, str(raw), f.name, str(COLS), str(ROWS)],
            capture_output=True,
            text=True,
        )
    if run.returncode != 0:
        # The tool panics with "<raw path>: <reader error>"; keep the error
        # alone so the record does not depend on where the sample lives.
        said = [line for line in run.stderr.splitlines() if line.startswith(f"{raw}: ")]
        raise ValueError(said[0][len(f"{raw}: ") :] if said else f"exit status {run.returncode}")
    lines = run.stdout.splitlines()
    head = lines[0].split()
    neutral = None if head[1] == "none" else [float(v) for v in head[1:]]
    rows = []
    for line in lines[1:]:
        v = line.split()
        col, row = int(v[0]), int(v[1])
        cam = [float(x) for x in v[2:5]]
        jpg = [float(x) for x in v[5:8]]
        rows.append((col, row, cam, jpg, float(v[8])))
    return neutral, rows


def usable(rows, neutral):
    out = []
    for col, row, cam, jpg, clipped in rows:
        u, v = (col + 0.5) / COLS, (row + 0.5) / ROWS
        if min(u, v, 1 - u, 1 - v) < MARGIN or clipped > 0:
            continue
        if max(cam) > 0.9 or min(cam) < 0.002:
            continue
        if max(jpg) > 0.8 or min(jpg) < 0.004:
            continue
        out.append(([cam[i] / neutral[i] for i in range(3)], jpg))
    return out


def fit_rows(xs, ts):
    """Rows `m` minimizing sum (m.x - t)^2 with m.(1,1,1) = 1."""
    a = [[sum(x[r] * x[c] for x in xs) for c in range(3)] for r in range(3)]
    ainv = invert(a)
    ones = [1.0, 1.0, 1.0]
    u = mat_vec(ainv, ones)
    m = []
    for ch in range(3):
        b = [sum(x[r] * t[ch] for x, t in zip(xs, ts)) for r in range(3)]
        m0 = mat_vec(ainv, b)
        lam = (1 - sum(m0)) / sum(u)
        m.append([m0[k] + lam * u[k] for k in range(3)])
    return m


def lab(xyz):
    w = xy_to_xyz(D65_XY)

    def f(t):
        return t ** (1 / 3) if t > 216 / 24389 else (24389 / 27 * t + 16) / 116

    fx, fy, fz = (f(xyz[i] / w[i]) for i in range(3))
    return 116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz)


def chroma_error(m, xs, ts):
    """Median and 90th percentile CIELAB difference of chromaticity at the
    target's luminance, and the target colours' a*b* standard deviation."""
    errors, ab = [], []
    for x, t in zip(xs, ts):
        p = mat_vec(SRGB_TO_XYZ, mat_vec(m, x))
        q = mat_vec(SRGB_TO_XYZ, t)
        if p[1] <= 0 or q[1] <= 0:
            errors.append(99.0)
            continue
        lp = lab([v / p[1] * 0.18 for v in p])
        lq = lab([v / q[1] * 0.18 for v in q])
        errors.append(math.hypot(lp[1] - lq[1], lp[2] - lq[2]))
        ab.append(lq[1:])
    errors.sort()
    n = len(ab)
    ma, mb = sum(a for a, _ in ab) / n, sum(b for _, b in ab) / n
    spread = math.sqrt(sum((a - ma) ** 2 + (b - mb) ** 2 for a, b in ab) / n)
    return errors[len(errors) // 2], errors[int(len(errors) * 0.9)], spread


def fit(samples):
    """The white-preserving matrix that best maps each block's camera
    chromaticity to its JPEG chromaticity. Normalizing every block to unit sum
    leaves out exposure and the JPEG's tone curve; the worst blocks (texture
    the two renderings place differently) are dropped and the rest refitted."""
    xs = [[v / sum(x) for v in x] for x, _ in samples]
    ts = [[v / sum(t) for v in t] for _, t in samples]
    keep = list(range(len(xs)))
    for _ in range(ITERATIONS):
        m = fit_rows([xs[i] for i in keep], [ts[i] for i in keep])
        residual = {
            i: sum((a - b) ** 2 for a, b in zip(mat_vec(m, xs[i]), ts[i])) for i in range(len(xs))
        }
        keep = sorted(range(len(xs)), key=residual.get)[: int(len(xs) * (1 - TRIM))]
    return m, chroma_error(m, [xs[i] for i in keep], [ts[i] for i in keep])


def color_matrix(m, neutral, code):
    """XYZ -> camera under the preset light `code` whose neutral is `neutral`."""
    w = white_xy(TEMPERATURE[code])
    cam_to_xyz = mat_mul(
        bradford(D65_XY, w), mat_mul(SRGB_TO_XYZ, mat_mul(m, diag([1 / v for v in neutral])))
    )
    cm = invert(cam_to_xyz)
    cam = mat_vec(cm, xy_to_xyz(w))
    scale = 1 / max(cam)
    return [round(v * scale, 4) for row in cm for v in row]


def cct(xyz) -> float:
    """McCamy's approximation of a white's correlated colour temperature."""
    x, y = xyz[0] / sum(xyz), xyz[1] / sum(xyz)
    n = (x - 0.3320) / (0.1858 - y)
    return 449 * n**3 + 3525 * n**2 + 6823.3 * n + 5520.33


def reads_back(matrices) -> bool:
    """Whether the colour stage's as-shot solve (the pair interpolated in
    mired, iterated from 5003 K) reads each matrix's own light, as its
    response to that light's white, within 2 %."""
    (lo, m_lo), (hi, m_hi) = sorted(((TEMPERATURE[c], m) for c, m in matrices), key=lambda p: p[0])

    def camera_to_xyz(t):
        g = min(max((1 / t - 1 / hi) / (1 / lo - 1 / hi), 0.0), 1.0)
        m = [a * g + b * (1 - g) for a, b in zip(m_lo, m_hi)]
        return invert([m[0:3], m[3:6], m[6:9]])

    for want, m in ((lo, m_lo), (hi, m_hi)):
        neutral = mat_vec([m[0:3], m[3:6], m[6:9]], xy_to_xyz(white_xy(want)))
        t = 5003.0
        for _ in range(30):
            t = cct(mat_vec(camera_to_xyz(t), neutral))
        if abs(t - want) > 0.02 * want:
            return False
    return True


def pick(found: dict, codes):
    return next(((c, found[c]) for c in codes if c in found), None)


def body(raw: Path, tool: str) -> dict:
    data = raw.read_bytes()
    is_raf = data.startswith(RAF_MAGIC)
    if is_raf:
        meta = raf_meta
    elif data[4:12] == CR3_MAGIC:
        meta = cr3_meta
    else:
        meta = cr2_meta if is_cr2(data) else rw2_meta
    make, model, jpeg, found = meta(data)
    daylight_codes, tungsten_codes = (
        (RAF_DAYLIGHT, RAF_TUNGSTEN) if is_raf else (DAYLIGHT, TUNGSTEN)
    )
    # A sample written under a regional name stands for its body.
    model = next(
        (body for body, names in SAME_CAMERA.items() if model.upper() in map(str.upper, names)),
        model,
    )
    entry = {
        "make": make,
        "model": model,
        "aliases": SAME_CAMERA.get(model, []),
        "sample": raw.name,
        "sha256": hashlib.sha256(data).hexdigest(),
    }
    if jpeg is None:
        return entry | {"rejected": "no embedded JPEG"}
    if is_raf and (why := raf_film_rendering(jpeg)):
        return entry | {"rejected": why}
    neutral, rows = blocks(raw, jpeg, tool)
    if neutral is None:
        return entry | {"rejected": "no as-shot white balance"}
    daylight = pick(found, daylight_codes)
    if daylight is None:
        return entry | {"rejected": "no daylight white-balance preset"}
    samples = usable(rows, neutral)
    if len(samples) < MIN_BLOCKS:
        return entry | {"rejected": f"{len(samples)} usable blocks"}
    m, (median, p90, spread) = fit(samples)
    entry |= {
        "blocks": len(samples),
        "median_de": round(median, 2),
        "p90_de": round(p90, 2),
        "chroma_spread": round(spread, 1),
    }
    if spread < MIN_CHROMA_SPREAD:
        return entry | {"rejected": "too little colour in the scene"}
    if median > MAX_MEDIAN_DE:
        return entry | {"rejected": "matrix does not reproduce the camera JPEG"}
    if why := REVIEW_REJECTED.get(entry["sha256"]):
        return entry | {"rejected": why}
    pair = [daylight] + ([t] if (t := pick(found, tungsten_codes)) else [])
    matrices = [(code, color_matrix(m, n, code)) for code, n in pair]
    if len(matrices) == 2 and not reads_back(matrices):
        # The fit and the tungsten preset disagree; the daylight matrix alone
        # still reads its own light.
        matrices = matrices[:1]
        entry["note"] = "tungsten matrix dropped: the pair does not read back its lights"
    return entry | {
        "illuminants": [code for code, _ in matrices],
        "matrices": [cm for _, cm in matrices],
    }


def fuji_jpeg(tags: dict | None, order: str = "<", note_magic: bytes = b"FUJIFILM") -> bytes:
    """A JPEG holding only an Exif segment whose Exif IFD carries a maker note
    with `tags` (tag -> SHORT); `None` leaves out the Exif IFD."""
    note = b""
    if tags is not None:
        entries = b"".join(
            struct.pack("<HHIHH", tag, 3, 1, value, 0) for tag, value in sorted(tags.items())
        )
        note = note_magic + struct.pack("<I", 12) + struct.pack("<H", len(tags)) + entries
        note += b"\0\0\0\0"
    head = (b"II*\0" if order == "<" else b"MM\0*") + struct.pack(order + "I", 8)
    if tags is None:
        tiff = head + struct.pack(order + "H", 0) + b"\0\0\0\0"
    else:
        exif_at = 8 + 2 + 12 + 4
        note_at = exif_at + 2 + 12 + 4
        ifd0 = struct.pack(order + "HHHII", 1, TAG_EXIF_IFD, 4, 1, exif_at) + b"\0\0\0\0"
        exif = struct.pack(order + "HHHII", 1, TAG_MAKER_NOTE, 7, len(note), note_at)
        tiff = head + ifd0 + exif + b"\0\0\0\0" + note
    payload = b"Exif\0\0" + tiff
    return b"\xff\xd8\xff\xe1" + struct.pack(">H", len(payload) + 2) + payload + b"\xff\xda"


def self_check() -> None:
    film, sat = TAG_FUJI_FILM_MODE, TAG_FUJI_SATURATION
    for order in "<>":
        assert raf_film_rendering(fuji_jpeg({film: 0, sat: 0}, order)) is None
        assert "film simulation 0x200" in raf_film_rendering(fuji_jpeg({film: 0x200}, order))
        assert "film simulation 0x600" in raf_film_rendering(fuji_jpeg({film: 0x600, sat: 0}, order))
        assert "saturation 0x100" in raf_film_rendering(fuji_jpeg({sat: 0x100}, order))
        assert "saturation 0x8000" in raf_film_rendering(fuji_jpeg({sat: 0x8000}, order))
        # Bodies older than the film-simulation menu record neither tag.
        assert raf_film_rendering(fuji_jpeg({0x1000: 3}, order)) is None
        assert raf_film_rendering(fuji_jpeg({film: 0x200}, order, b"NIKON\0\0\0")) is None
        assert raf_film_rendering(fuji_jpeg(None, order)) is None
    # LibRaw's white-balance factors, truncated as the reader truncates them.
    for model, red, blue in [
        ("FinePix S5000", 150, 105),
        ("FinePixS2Pro", 150, 105),
        ("DBP for GX680", 127, 102),
        ("FinePix S5500", 167, 119),
        ("X-S20", 167, 119),
    ]:
        cr, cb = raf_wb_correction(model)
        assert (int(167 * cr), int(119 * cb)) == (red, blue), model
    # Canon colour data: Daylight 5200 K, Shade, Cloudy 6000 K, Tungsten
    # 3200 K, five words each, from the layout's Daylight word (#1865).
    def canon_words(version, length, at):
        words = [0] * length
        words[0] = version
        for i, (r, b, k) in enumerate([(2000, 1500, 5200), (2400, 1300, 7000), (2200, 1400, 6000), (1500, 2300, 3200)]):
            words[at + 5 * i : at + 5 * i + 5] = [r, 1024, 1024, b, k]
        return struct.pack(f"<{length}H", *words)

    for version, length, at in [(7, 1338, 83), (9, 1346, 83), (10, 1273, 103), (10, 1275, 103)]:
        found = canon_presets(canon_words(version, length, at))
        assert sorted(found) == [20, 24], (version, length, found)
        assert found[24] == [1024 / 1500, 1.0, 1024 / 2300], (version, length)
    # Version 10 at another length is ColorData7, whose layout is not read.
    assert canon_presets(canon_words(10, 1312, 103)) == {}
    # Words 63 to 122 copied from real files (raw.pixls.us EOS 550D IMG_4047,
    # 60D IMG_2014, Rebel T5 IMG_0764), checked against ExifTool's reading of
    # the same files: Daylight, Cloudy and Tungsten levels. The offsets above
    # build their own words, so these catch a wrong Daylight word on their own.
    real = {
        (7, 1338): [2097, 1024, 1024, 1678, 4806, 2097, 1024, 1024, 1678, 4806, 1849, 1026, 1020, 1975, 3928, 645, 1170, 1170, 605, 3928, 2175, 1024, 1024, 1570, 5200, 2509, 1024, 1024, 1339, 7000, 2346, 1024, 1024, 1446, 6000, 1556, 1024, 1024, 2362, 3200, 1928, 1024, 1024, 2203, 3763, 2175, 1024, 1024, 1570, 5212, 2411, 1024, 1024, 1434, 6226, 2583, 1024, 1024, 1189, 9068],
        (9, 1346): [2189, 1024, 1024, 1574, 5212, 2064, 1024, 1024, 1675, 4742, 1752, 1025, 1022, 1894, 3900, 669, 1170, 1170, 619, 3907, 2189, 1024, 1024, 1574, 5200, 2545, 1024, 1024, 1336, 7000, 2362, 1024, 1024, 1446, 6000, 1547, 1024, 1024, 2399, 3200, 1956, 1024, 1024, 2226, 3807, 1859, 1024, 1024, 1938, 4000, 2439, 1024, 1024, 1434, 6245, 1444, 1024, 1024, 3616, 2647],
        (10, 1275): [2060, 1024, 1024, 1531, 5108, 2060, 1024, 1024, 1531, 5108, 1975, 1024, 1024, 1621, 4730, 1975, 1024, 1024, 1621, 4730, 1975, 1024, 1024, 1621, 4730, 1975, 1024, 1024, 1621, 4730, 1849, 1023, 1023, 1696, 4374, 634, 1170, 1170, 694, 4391, 2131, 1024, 1024, 1540, 5200, 2461, 1024, 1024, 1309, 7000, 2294, 1024, 1024, 1415, 6000, 1529, 1024, 1024, 2315, 3200],
    }
    exiftool = {
        # Daylight (R, B), Cloudy (R, B), Tungsten (R, B); G = 1024.
        (7, 1338): ((2175, 1570), (2346, 1446), (1556, 2362)),
        (9, 1346): ((2189, 1574), (2362, 1446), (1547, 2399)),
        (10, 1275): ((2131, 1540), (2294, 1415), (1529, 2315)),
    }
    for (version, length), excerpt in real.items():
        words = [0] * length
        words[0] = version
        words[63 : 63 + len(excerpt)] = excerpt
        found = canon_presets(struct.pack(f"<{length}H", *words))
        (dr, db), (cr, cb), (tr, tb) = exiftool[(version, length)]
        assert found[24] == [1024 / tr, 1.0, 1024 / tb], (version, found)
        f = (1 / 5200 - 1 / D55) / (1 / 5200 - 1 / 6000)
        d55 = [1024 / dr + f * (1024 / cr - 1024 / dr), 1.0, 1024 / db + f * (1024 / cb - 1024 / db)]
        assert all(abs(a - b) < 1e-12 for a, b in zip(found[20], d55)), (version, found)
    print("fit-camera-jpeg-matrices: self-check OK")


def main() -> None:
    if sys.argv[1:] == ["--self-check"]:
        self_check()
        return
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    root, tool = Path(sys.argv[1]), sys.argv[2]
    files = sorted(
        p
        for p in root.rglob("*")
        if p.suffix.upper() in (".RW2", ".RWL", ".RAW", ".CR3", ".CR2", ".RAF")
    )
    # Fits of samples not in this run are kept, so one maker can be refitted alone.
    names = {p.name for p in files}
    old = json.loads(OUT.read_text()) if OUT.exists() else []
    fits = [e for e in old if e["sample"] not in names]
    for raw in files:
        try:
            entry = body(raw, tool)
        except (ValueError, subprocess.CalledProcessError, KeyError, struct.error) as e:
            entry = {"sample": raw.name, "rejected": f"unreadable: {e}"}
        print(json.dumps(entry), file=sys.stderr)
        fits.append(entry)
    fits.sort(key=lambda e: (e.get("make", ""), e.get("model", ""), e["sample"]))
    OUT.write_text(json.dumps(fits, indent=1) + "\n")


if __name__ == "__main__":
    main()
