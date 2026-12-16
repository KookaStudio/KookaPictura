#!/usr/bin/env python3
"""Regenerate the per-camera colour matrices vendor raw files use (#1465).

Each matrix is fitted from measured camera spectral sensitivities, not copied:
for a training set of reflectance spectra lit by a CIE illuminant, it is the
3 x 3 map from camera response to CIE 1931 XYZ that keeps the illuminant's
white exact and otherwise minimizes the squared XYZ error. The DNG-style
`ColorMatrix` (XYZ -> camera) is its inverse, scaled so the illuminant white
(Y = 1) has a largest camera component of 1. One matrix is fitted under CIE
illuminant A and one under D65, the pair the camera colour stage interpolates.

Sources (download them yourself; see assets/PROVENANCE.md):
- camera sensitivities, the 190-patch training spectra, the CIE 1931 colour
  matching functions and model aliases: AcademySoftwareFoundation/rawtoaces-data
  at commit e9b8503cf8a0641f40e5345d9757bde60c15f423 (Apache-2.0; the CMF file
  is the CIE's, CC-BY-4.0)
  https://github.com/AcademySoftwareFoundation/rawtoaces-data
- CIE standard illuminant D65, doi:10.25039/CIE.DS.hjfjmt59 (CC BY-SA 4.0)
  https://files.cie.co.at/Publications-datasets/CIE_std_illum_D65.csv
CIE illuminant A is computed from its Planckian definition.

Panasonic (#1542) and Canon CR3 (#1574) and CR2 (#1583) bodies without
published sensitivities take the matrices
`scripts/fit-camera-jpeg-matrices.py` fitted from each body's own camera JPEG
and recorded in `scripts/camera-jpeg-fits.json`; this script copies the
accepted ones. A body with sensitivities keeps the spectral fit. A Fujifilm
body none of whose samples fits takes a same-sensor sibling's camera-JPEG fit
(`JPEG_PROXIES`, #1622).

Regenerate with:
  git clone https://github.com/AcademySoftwareFoundation/rawtoaces-data
  git -C rawtoaces-data checkout e9b8503cf8a0641f40e5345d9757bde60c15f423
  python3 scripts/gen-camera-matrices.py rawtoaces-data CIE_std_illum_D65.csv
"""

from __future__ import annotations

from importlib import import_module
import json
import math
import sys
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parent
DNG = SCRIPTS.parent / "crates/pictura-codec/src/dng"
SONY = import_module("sony-raw-calibration")
OUT = DNG / "camera_matrices.rs"
# The camera-JPEG rows live in their own file, keeping each under the size cap.
JPEG_OUT = DNG / "camera_jpeg_matrices.rs"
SONY_OUT = DNG / "sony_camera_jpeg_matrices.rs"
FUJI_OUT = DNG / "fujifilm_camera_jpeg_matrices.rs"
SONY_FITS = SCRIPTS / "sony-camera-jpeg-fits.json"

WAVELENGTHS = range(380, 781, 5)

# Bodies whose raw files the vendor readers open, by rawtoaces-data file stem:
# Canon bodies that write CR2 or CR3 (#1474),
# Nikon bodies that write NEF (#1469), Sony bodies that write ARW (#1470) and
# Panasonic bodies that write RW2 (#1542).
BODIES = [
    "Canon_Digital_Rebel_XTi",
    "Canon_EOS-1D_X_Mark_II",
    "Canon_EOS-1Ds_Mark_II",
    "Canon_EOS-1Ds_Mark_III",
    "Canon_EOS_100D",
    "Canon_EOS_200D",
    "Canon_EOS_5D",
    "Canon_EOS_5DS",
    "Canon_EOS_5D_Mark_II",
    "Canon_EOS_5D_Mark_III",
    "Canon_EOS_5D_Mark_IV",
    "Canon_EOS_600D",
    "Canon_EOS_M",
    "Canon_EOS_R",
    "Canon_EOS_R10",
    "Canon_EOS_R5",
    "Canon_EOS_R5m2",
    "Canon_EOS_R6",
    "Canon_EOS_R6m2",
    "Canon_EOS_200D_II",
    # Its alias the EOS 6D Mark II (same sensor) writes CR2.
    "Canon_EOS_RP",
    "Canon_PowerShot_S90",
    "Nikon_D200",
    "Nikon_D3300",
    "Nikon_D5100",
    "Nikon_D5300",
    "Nikon_D70",
    "Nikon_D700",
    "Nikon_D7000",
    # Its alias the D800 (same sensor) writes NEF too.
    "Nikon_D800E",
    "Nikon_D810",
    "Nikon_D850",
    # Its alias the Z 6II (same sensor) writes NEF too.
    "Nikon_Z_f",
    "Panasonic_DC-GX9",
    "Sony_DSC-RX100M4",
    "Sony_ILCE-6400",
    "Sony_ILCE-7CM2",
    "Sony_ILCE-7M3",
    "Sony_ILCE-7M4",
    "Sony_ILCE-7RM2",
    # Its alias the ILCE-7RM3A (same sensor) writes ARW too.
    "Sony_ILCE-7RM3",
    # Its aliases the ILCE-7RM4A and ILCE-7RM5 (same sensor) write ARW too.
    "Sony_ILCE-7RM4",
    "Sony_ILCE-7SM2",
    "Sony_ILCE-7SM3",
    "Sony_ILCE-9",
]

# Bodies with no published sensitivities that take a fitted body's matrices,
# by owner decision (#1469): (make, Exif model, BODIES stem, why). Approximate.
PROXIES = [
    ("Nikon", "NIKON D100", "Nikon_D70", "same 6 MP Sony ICX413 CCD"),
    (
        "Nikon",
        "NIKON D7100",
        "Nikon_D5300",
        "same-generation 24 MP APS-C without low-pass filter; lower confidence",
    ),
    (
        "Nikon",
        "COOLPIX P7100",
        "Canon_PowerShot_S90",
        "same 10 MP 1/1.7-inch Sony ICX685 CCD",
    ),
    # The 600D's 18 MP sensor: its spectral matrices miss every body's camera
    # JPEG by 2 to 8 dE median (over the fit script's 4.0 limit on some, so
    # approximate), where each body's own single-scene JPEG fit misses the
    # others' scenes by up to 20 (#1865). The 7D was scored on two full-size
    # raw.pixls.us files once its 5360 x 3516 plane took the sensor's phase.
    *(
        ("Canon", model, "Canon_EOS_600D", "same 18 MP APS-C CMOS")
        for model in (
            "Canon EOS 550D",
            "Canon EOS Rebel T2i",
            "Canon EOS Kiss X4",
            "Canon EOS 60D",
            "Canon EOS 1200D",
            "Canon EOS Rebel T5",
            "Canon EOS Kiss X70",
            "Canon EOS 7D",
        )
    ),
]

# Fujifilm bodies none of whose samples fits that take a camera-JPEG-fitted
# sibling's matrices, by owner decision (#1622): (make, Exif model, fitted
# Exif model, why). Only verified same-sensor pairs; approximate. #1739 adds
# the X-Trans III, F600EXR, F900EXR, X-A3 and X-A10 pairs.
JPEG_PROXIES = [
    ("FUJIFILM", "X-Pro1", "X-M1", "same 16 MP X-Trans CMOS"),
    ("FUJIFILM", "X-E1", "X-M1", "same 16 MP X-Trans CMOS"),
    ("FUJIFILM", "X-E2", "X-E2S", "same 16 MP X-Trans CMOS II"),
    ("FUJIFILM", "X100S", "X-E2S", "same 16 MP X-Trans CMOS II"),
    ("FUJIFILM", "X100T", "X-E2S", "same 16 MP X-Trans CMOS II"),
    ("FUJIFILM", "X-T3", "X-T30", "same 26 MP X-Trans CMOS 4"),
    ("FUJIFILM", "X100V", "X-T30", "same 26 MP X-Trans CMOS 4"),
    ("FUJIFILM", "X-E4", "X-T30", "same 26 MP X-Trans CMOS 4"),
    ("FUJIFILM", "X-H2", "X-T5", "same 40 MP X-Trans CMOS 5 HR"),
    ("FUJIFILM", "X100VI", "X-T5", "same 40 MP X-Trans CMOS 5 HR"),
    ("FUJIFILM", "GFX100S", "GFX 100", "same 102 MP medium-format sensor"),
    ("FUJIFILM", "GFX50S II", "GFX 50S", "same 51 MP medium-format sensor"),
    ("FUJIFILM", "X-A1", "X-A2", "same 16 MP APS-C Bayer sensor"),
    ("FUJIFILM", "X-T100", "X-A5", "same 24 MP APS-C Bayer sensor"),
    ("FUJIFILM", "X-T200", "X-A7", "same 24 MP APS-C Bayer sensor"),
    ("FUJIFILM", "X-S1", "X10", "same 12 MP 2/3-inch EXR CMOS"),
    ("FUJIFILM", "XF1", "X10", "same 12 MP 2/3-inch EXR CMOS"),
    ("FUJIFILM", "X-H1", "X-T2", "same 24 MP X-Trans CMOS III"),
    ("FUJIFILM", "X-Pro2", "X-T2", "same 24 MP X-Trans CMOS III"),
    ("FUJIFILM", "X-E3", "X-T2", "same 24 MP X-Trans CMOS III"),
    ("FUJIFILM", "X100F", "X-T2", "same 24 MP X-Trans CMOS III"),
    ("FUJIFILM", "X-T20", "X-T2", "same 24 MP X-Trans CMOS III"),
    ("FUJIFILM", "FinePix F600EXR", "FinePix F550EXR", "same 16 MP 1/2-inch EXR CMOS"),
    ("FUJIFILM", "FinePix F900EXR", "FinePix HS50EXR", "same 16 MP 1/2-inch EXR CMOS II"),
    ("FUJIFILM", "X-A3", "X-A5", "same 24 MP APS-C Bayer sensor"),
    ("FUJIFILM", "X-A10", "X-A2", "same 16 MP APS-C Bayer sensor"),
]

HEADER = """\
//! Per-camera colour matrices for raw files that embed none (#1465).
//!
//! Generated by scripts/gen-camera-matrices.py; do not edit. Most matrices are
//! fitted from camera spectral sensitivities in AcademySoftwareFoundation/
//! rawtoaces-data (Apache-2.0) under CIE illuminants A and D65, with the CIE
//! 1931 observer. Bodies without published sensitivities take approximate
//! matrices fitted from their own camera JPEGs, in `camera_jpeg_matrices.rs`
//! and `fujifilm_camera_jpeg_matrices.rs`. No Adobe or dcraw matrix is used.
//! See assets/PROVENANCE.md. `model` keys are normalized by
//! `vendor::model_key`.

/// One camera's fitted XYZ → camera matrices, row-major, each with the EXIF
/// `LightSource` code of the light it was fitted under (one or two).
pub(super) struct CameraMatrices {
    pub make: &'static str,
    pub models: &'static [&'static str],
    pub matrices: &'static [(u16, [f64; 9])],
}

#[rustfmt::skip]
pub(super) const CAMERAS: &[CameraMatrices] = &[
"""

JPEG_HEADER = """\
//! Approximate colour matrices for raw bodies without published spectral
//! sensitivities, fitted from each body's own camera JPEG (#1542, #1574,
//! #1579, #1583). Fujifilm's are in `fujifilm_camera_jpeg_matrices.rs`.
//!
//! Generated by scripts/gen-camera-matrices.py from
//! scripts/camera-jpeg-fits.json (scripts/fit-camera-jpeg-matrices.py); do not
//! edit. These reproduce the maker's rendering and are not a colorimetric
//! calibration. See assets/PROVENANCE.md.

use super::camera_matrices::CameraMatrices;

#[rustfmt::skip]
pub(super) const JPEG_CAMERAS: &[CameraMatrices] = &[
"""


def model_key(make: str, model: str) -> str:
    """Keep in step with `vendor::model_key` in the Rust reader."""
    words = model.upper().replace("-", " ").split()
    make_word = make_key(make)
    if words and words[0] == make_word:
        words = words[1:]
    return " ".join(w for w in words if w not in ("EOS", "DIGITAL"))


def make_key(make: str) -> str:
    words = make.upper().split()
    return words[0] if words else ""


def spectrum(data: dict, column: int | None = None) -> list:
    return [
        data[str(w)] if column is None else data[str(w)][column] for w in WAVELENGTHS
    ]


def load(path: Path) -> dict:
    return json.loads(path.read_text())["spectral_data"]["data"]["main"]


def illuminant_a() -> list:
    c2 = 1.435e7
    return [
        100.0
        * (560.0 / w) ** 5
        * (math.exp(c2 / (2848 * 560)) - 1)
        / (math.exp(c2 / (2848 * w)) - 1)
        for w in WAVELENGTHS
    ]


def illuminant_d65(path: Path) -> list:
    table = {}
    for line in path.read_text().splitlines():
        if line.strip():
            w, v = line.split(",")[:2]
            table[int(float(w))] = float(v)
    return [table[w] for w in WAVELENGTHS]


def integrate(weights: list, light: list, reflectance: list) -> float:
    return sum(a * b * c for a, b, c in zip(weights, light, reflectance))


def invert(m: list) -> list:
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


def mat_vec(m: list, v: list) -> list:
    return [sum(m[r][k] * v[k] for k in range(3)) for r in range(3)]


def fit_row(cams: list, targets: list, white_cam: list, white_target: float) -> list:
    """Least-squares `b` with `b . cam ~ target`, subject to `b . white_cam =
    white_target` (closed form via a Lagrange multiplier)."""
    gram = [[sum(c[i] * c[j] for c in cams) for j in range(3)] for i in range(3)]
    inv = invert(gram)
    rhs = [sum(c[i] * t for c, t in zip(cams, targets)) for i in range(3)]
    b0 = mat_vec(inv, rhs)
    g = mat_vec(inv, white_cam)
    lam = (white_target - sum(x * y for x, y in zip(b0, white_cam))) / sum(
        x * y for x, y in zip(g, white_cam)
    )
    return [x + lam * y for x, y in zip(b0, g)]


def lab(xyz: list, white: list) -> list:
    def f(t: float) -> float:
        return t ** (1 / 3) if t > (6 / 29) ** 3 else t / (3 * (6 / 29) ** 2) + 4 / 29

    fx, fy, fz = (f(v / w) for v, w in zip(xyz, white))
    return [116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz)]


def fit(sens: list, cmf: list, patches: list, light: list) -> tuple:
    norm = integrate(cmf[1], light, [1.0] * len(light))
    white_xyz = [integrate(cmf[k], light, [1.0] * len(light)) / norm for k in range(3)]
    white_cam = [integrate(sens[k], light, [1.0] * len(light)) for k in range(3)]
    xyzs = [[integrate(cmf[k], light, p) / norm for k in range(3)] for p in patches]
    cams = [[integrate(sens[k], light, p) for k in range(3)] for p in patches]
    cam_to_xyz = [
        fit_row(cams, [x[k] for x in xyzs], white_cam, white_xyz[k]) for k in range(3)
    ]
    xyz_to_cam = invert(cam_to_xyz)
    peak = max(mat_vec(xyz_to_cam, white_xyz))
    matrix = [[v / peak for v in row] for row in xyz_to_cam]
    errors = []
    for c, x in zip(cams, xyzs):
        a, b = lab(mat_vec(cam_to_xyz, c), white_xyz), lab(x, white_xyz)
        errors.append(math.dist(a, b))
    return matrix, sum(errors) / len(errors), max(errors)


# EXIF `LightSource` codes of the spectral fits.
LIGHT_SOURCE = {"A": 17, "D65": 21}


def rust_matrix(m: list) -> str:
    rows = "".join(
        "                " + ", ".join(f"{v:.6f}" for v in row) + ",\n" for row in m
    )
    return "[\n" + rows + "            ]"


def row(make: str, keys: list, fitted: list) -> str:
    """`fitted`: (LightSource code, 3 x 3 matrix) pairs."""
    models = ", ".join(f'"{k}"' for k in keys)
    matrices = "".join(f"            ({code}, {rust_matrix(m)}),\n" for code, m in fitted)
    return (
        "    CameraMatrices {\n"
        f'        make: "{make_key(make)}",\n'
        f"        models: &[{models}],\n"
        f"        matrices: &[\n{matrices}        ],\n"
        "    },\n"
    )


def jpeg_fit_rows(taken: set, by_key: dict) -> list:
    """The accepted camera-JPEG fits of bodies without a spectral fit; of a
    body's several samples, the first with both matrices, else the first;
    `by_key` gathers each row's matrices by (make key, model key). Each row
    comes with its make key."""
    fits = json.loads((SCRIPTS / "camera-jpeg-fits.json").read_text())
    accepted = [f for f in fits if "matrices" in f and make_key(f["make"]) != "SONY"]

    def key_of(fit):
        return (make_key(fit["make"]), model_key(fit["make"], fit["model"]))

    chosen = {}
    for fit in accepted:
        best = chosen.get(key_of(fit))
        if best is None or (len(best["matrices"]) < 2 <= len(fit["matrices"])):
            chosen[key_of(fit)] = fit
    out = []
    for fit in accepted:
        key = key_of(fit)
        if key in taken or chosen[key] is not fit:
            continue
        taken.add(key)
        keys = [key[1]] + [model_key(fit["make"], a) for a in fit.get("aliases", [])]
        comment = f"    // Fitted from the camera JPEG in {fit['sample']}; approximate.\n"
        pairs = [
            (code, [m[0:3], m[3:6], m[6:9]])
            for code, m in zip(fit["illuminants"], fit["matrices"])
        ]
        by_key[key] = pairs
        out.append((key[0], comment + row(fit["make"], sorted(keys), pairs)))
    return out


FUJI_HEADER = """\
//! Approximate colour matrices for Fujifilm RAF bodies, fitted from each
//! body's own camera JPEG rendered in Provia / Standard at normal saturation
//! (#1473, #1621, #1622), and same-sensor proxies of those fits.
//!
//! Generated by scripts/gen-camera-matrices.py from
//! scripts/camera-jpeg-fits.json (scripts/fit-camera-jpeg-matrices.py); do not
//! edit. These reproduce the maker's rendering and are not a colorimetric
//! calibration. See assets/PROVENANCE.md.

use super::camera_matrices::CameraMatrices;

// Fitted values that happen to round like a constant (0.785300) are data.
#[allow(clippy::approx_constant)]
#[rustfmt::skip]
pub(super) const FUJIFILM_JPEG_CAMERAS: &[CameraMatrices] = &[
"""

SONY_HEADER = """\
//! Qualified approximate Sony ARW matrices (#1525).
//!
//! Generated by scripts/gen-camera-matrices.py from scripts/sony-camera-jpeg-fits.json.

use super::camera_matrices::CameraMatrices;

#[rustfmt::skip]
pub(super) const SONY_JPEG_CAMERAS: &[CameraMatrices] = &[
"""


def sony_jpeg_rows(taken: set, candidates: list) -> list:
    """Render only qualified Sony fits uncovered by the measured table."""
    out, seen = [], set(taken)
    for candidate in sorted(candidates, key=lambda fit: fit.get("model", "")):
        if not SONY.qualified(candidate):
            continue
        model = model_key("SONY", candidate["model"])
        key = ("SONY", model)
        if key in seen:
            continue
        seen.add(key)
        out.append(
            f"    // Camera JPEG fit from {candidate['sample']}; approximate.\n"
            '    CameraMatrices {\n'
            '        make: "SONY",\n'
            f'        models: &["{model}"],\n'
            '        matrices: &[\n'
        )
        for code, values in zip(candidate["illuminants"], candidate["matrices"]):
            matrix = ", ".join(f"{v:.4f}" for v in values)
            out.append(f"            ({code}, [{matrix}]),\n")
        out.append("        ],\n    },\n")
    return out


def check_sony_jpeg_selection():
    capture = {
        "sample": "train.ARW", "license": SONY.CC0, "sha256": "a" * 64,
        "url": "https://raw.pixls.us/getfile.php/45/nice/train.ARW",
        "scene": "park", "credit": "catalog 45",
        "jpeg_sha256": "c" * 64, "date": "2021:01:01 12:00:00",
        "settings": {"Sony:CreativeStyle": "Standard"}, "preview_metadata": {},
    }
    metrics = {"blocks": 100, "median_de": 2.0, "p90_de": 8.0, "chroma_spread": 10.0}
    candidate = {
        "make": "SONY", "model": "ILCE-6300", "sample": capture["sample"],
        "train": capture, "holdout": capture | {
            "sample": "holdout.ARW", "sha256": "b" * 64, "scene": "market",
            "jpeg_sha256": "d" * 64, "date": "2021:01:02 12:00:00",
            "url": "https://raw.pixls.us/getfile.php/46/nice/holdout.ARW",
        },
        "training_metrics": metrics, "holdout_metrics": metrics,
        "illuminants": [9], "matrices": [[1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]],
    }
    rendered = "".join(sony_jpeg_rows(set(), [candidate]))
    assert rendered.count("CameraMatrices {") == 1
    assert 'models: &["ILCE 6300"]' in rendered
    assert sony_jpeg_rows({("SONY", "ILCE 6300")}, [candidate]) == []
    for invalid in (
        candidate | {"holdout": capture},
        candidate | {"holdout_metrics": {}},
        candidate | {"holdout_metrics": metrics | {"p90_de": 11.0}},
    ):
        assert sony_jpeg_rows(set(), [invalid]) == []


def main() -> int:
    if sys.argv[1:] == ["--self-check"]:
        check_sony_jpeg_selection()
        return 0
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    data = Path(sys.argv[1]) / "data"
    cmf_table = load(data / "cmf/cmf_1931.json")
    cmf = [spectrum(cmf_table, k) for k in range(3)]
    training = load(data / "training/training_spectral.json")
    patches = [[training[str(w)][i] for w in WAVELENGTHS] for i in range(190)]
    lights = {"A": illuminant_a(), "D65": illuminant_d65(Path(sys.argv[2]))}
    aliases = json.loads((data / "aliases.json").read_text())["data"]["camera"]["model"]

    out = [HEADER]
    by_stem = {}
    spectral = set()
    for stem in BODIES:
        doc = json.loads((data / f"camera/{stem}_380_780_5.json").read_text())
        make, model = doc["header"]["manufacturer"], doc["header"]["model"]
        sens_table = doc["spectral_data"]["data"]["main"]
        sens = [spectrum(sens_table, k) for k in range(3)]
        keys = {model_key(make, model)}
        for alias, target in aliases.get(make, {}).items():
            if target["make"] == make and target["model"] == model:
                keys.add(model_key(make, alias))
        fitted = []
        for name, light in lights.items():
            matrix, mean, worst = fit(sens, cmf, patches, light)
            fitted.append((LIGHT_SOURCE[name], matrix))
            print(
                f"{make} {model} {name}: training dE76 mean {mean:.2f} max {worst:.2f}",
                file=sys.stderr,
            )
        by_stem[stem] = fitted
        spectral.update((make_key(make), k) for k in keys)
        out.append(row(make, sorted(keys), fitted))
    # One row per source and basis, naming every proxy of it.
    proxy_rows = {}
    for make, model, stem, why in PROXIES:
        proxy_rows.setdefault((make, stem, why), []).append(model_key(make, model))
    for (make, stem, why), keys in proxy_rows.items():
        out.append(f"    // Proxy of {stem}: {why}.\n")
        out.append(row(make, sorted(keys), by_stem[stem]))
    out.append("];\n")
    jpeg_fitted = {}
    jpeg_rows = jpeg_fit_rows(spectral, jpeg_fitted)
    # One row per source, naming every proxy of it.
    by_source = {}
    for make, model, source, why in JPEG_PROXIES:
        by_source.setdefault((make, source, why), []).append(model)
    for (make, source, why), models in by_source.items():
        names = ", ".join(models)
        comment = f"    // Proxies of the {source} camera-JPEG fit ({why}): {names}; approximate.\n"
        source_key = (make_key(make), model_key(make, source))
        text = row(make, [model_key(make, m) for m in models], jpeg_fitted[source_key])
        jpeg_rows.append((make_key(make), comment + text))
    jpeg = [JPEG_HEADER] + [t for m, t in jpeg_rows if m != "FUJIFILM"] + ["];\n"]
    fuji = [FUJI_HEADER] + [t for m, t in jpeg_rows if m == "FUJIFILM"] + ["];\n"]
    sony = [SONY_HEADER] + sony_jpeg_rows(spectral, json.loads(SONY_FITS.read_text())) + ["];\n"]
    for path, text in ((OUT, out), (JPEG_OUT, jpeg), (SONY_OUT, sony), (FUJI_OUT, fuji)):
        path.write_text("".join(text))
        print(f"wrote {path}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
