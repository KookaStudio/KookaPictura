#!/usr/bin/env python3
"""Fit explicitly listed Sony ARW pairs offline. See OpenSpec sony-raw-colour."""

from __future__ import annotations

import argparse
import hashlib
from importlib import import_module
import json
import math
from pathlib import Path
import re
import subprocess
import sys
import tempfile

fit = import_module("fit-camera-jpeg-matrices")


def check_admission():
    sample = {
        "sample": "capture.ARW",
        "url": "https://raw.pixls.us/getfile.php/123/nice/capture.ARW",
        "license": CC0,
        "credit": "raw.pixls.us catalog ID 123",
        "sha256": "a" * 64,
        "scene": "stone church",
    }
    second = sample | {
        "sample": "other.ARW",
        "url": sample["url"].replace("/123/", "/124/"),
        "sha256": "b" * 64,
        "scene": "a market",
    }
    pair = {"model": "ILCE-6300", "train": sample, "holdout": second}
    validate_manifest([pair])
    for bad in (
        [pair] * (MAX_PAIRS + 1),
        [pair | {"holdout": second | {"license": "CC-BY-NC-SA-4.0"}}],
        [pair | {"holdout": second | {"sha256": sample["sha256"]}}],
        [pair | {"holdout": second | {"url": sample["url"] + "?retry=1"}}],
        [pair | {"holdout": second | {"scene": " STONE CHURCH "}}],
    ):
        expect_rejection(validate_manifest, bad)
    meta = {
        "IFD0:Make": "SONY",
        "IFD0:Model": "ILCE-6300",
        "Sony:CreativeStyle": "Standard",
        "Sony:PictureProfile": "Gamma Still - Standard/Neutral (PP2)",
        "SR2DataIFD1:ColorMode": "Vivid",
    }
    active_settings(meta, "ILCE-6300")
    expect_rejection(active_settings, meta, "ILCE-7M2")
    expect_rejection(active_settings, meta | {"Sony:CreativeStyle": "Portrait"}, "ILCE-6300")
    expect_rejection(active_settings, meta | {"Sony:PictureProfile": "Vivid"}, "ILCE-6300")
    expect_rejection(active_settings, meta | {"Sony:PictureProfile": "S-Log3"}, "ILCE-6300")
    expect_rejection(active_settings, meta | {"Sony:Contrast": 1}, "ILCE-6300")
    check_preview_metadata({"IFD0:Orientation": 1, "ExifIFD:ColorSpace": 1})
    check_preview_metadata({})
    expect_rejection(check_preview_metadata, {"IFD0:Orientation": 6})
    expect_rejection(check_preview_metadata, {"ExifIFD:ColorSpace": 65535})
    expect_rejection(check_preview_metadata, {"ICC_Profile:ProfileDescription": "Adobe RGB"})
    expect_rejection(check_preview_metadata, {"ICC-header:ColorSpaceData": "RGB "})
    expect_rejection(
        independent, {"date": "2016:09:27 10:51:44", "jpeg_sha256": "a" * 64},
        {"date": "2016:09:27 10:51:44", "jpeg_sha256": "b" * 64},
    )
    expect_rejection(independent, {"jpeg_sha256": "a" * 64}, {"jpeg_sha256": "a" * 64})
    base = (12, 12, [0.2, 0.3, 0.4], [0.2, 0.3, 0.4], 0.0, 0.0)
    # Block means alone miss clipping when just part of the block is blown.
    clean = [base] * fit.MIN_BLOCKS
    assert len(usable(clean, [1.0, 1.0, 1.0])) == fit.MIN_BLOCKS
    expect_rejection(usable, clean[:-1] + [(*base[:5], 0.02)], [1.0, 1.0, 1.0])
    expect_rejection(usable, clean, [0.0, 1.0, 1.0])


def check_holdout():
    identity = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]
    colours = [[0.7, 0.2, 0.1], [0.15, 0.7, 0.15], [0.1, 0.2, 0.7]] * 20
    assert score(identity, [(c, c) for c in colours])["p90_de"] == 0.0
    expect_rejection(score, identity, [(c, c[::-1]) for c in colours])
    expect_rejection(score, identity, [([0.3, 0.3, 0.3], [0.3, 0.3, 0.3])] * 60)


def expect_rejection(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError(f"{fn.__name__} accepted inadmissible input")


CC0 = "https://creativecommons.org/publicdomain/zero/1.0/"
MAX_PAIRS = 12
MAX_RAW_BYTES = 256 * 1024 * 1024
MAX_JPEG_BYTES = 32 * 1024 * 1024
MAX_MANIFEST_BYTES = 64 * 1024
MAX_P90_DE = 10.0
JPEG_CLIP = 0.01
MODEL = re.compile(r"(?:DSC|DSLR|ILCA|ILCE|ILME|NEX|SLT|ZV)-[A-Z0-9]+")
URL = re.compile(r"https://raw\.pixls\.us/getfile\.php/([1-9][0-9]*)/nice/[^/?#\r\n]+\.arw", re.I)
SHA = re.compile(r"[0-9a-f]{64}")
# SR2DataIFD stores the preset look bank, not the current shooting style.
SETTINGS = {
    "Sony:CreativeStyle": {"standard", "st", "none", "neutral", "nt"},
    "Sony:CreativeStyleSetting": {"standard", "st", "none", "neutral", "nt"},
    "Sony:CreativeLook": {"standard", "st", "neutral", "nt"},
    "Sony:ColorMode": {"standard", "st", "none", "neutral", "nt"},
    "Sony:PictureEffect": {"off", "none"},
    "Sony:PictureEffect2": {"off", "none"},
    "Sony:PictureProfile": {"off", "none", "gamma still - standard/neutral (pp2)"},
    "Sony:Contrast": {"0", "normal"},
    "Sony:ContrastSetting": {"0", "normal"},
    "Sony:Saturation": {"0", "normal"},
    "Sony:SaturationSetting": {"0", "normal"},
    "ExifIFD:Contrast": {"0", "normal"},
    "ExifIFD:Saturation": {"0", "normal"},
    "ExifIFD:ColorSpace": {"srgb"},
}
DATE = "ExifIFD:DateTimeOriginal"


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def validate_capture(sample):
    name = sample["sample"]
    require(
        re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_.-]*\.[aA][rR][wW]", name),
        "sample must be a local ARW basename",
    )
    url = URL.fullmatch(sample["url"])
    require(url and sample["license"] == CC0, "missing raw.pixls.us CC0 provenance")
    require(SHA.fullmatch(sample["sha256"]), "missing catalog SHA-256")
    for field in ("scene", "credit"):
        require(isinstance(sample[field], str) and sample[field].strip(), f"missing {field}")
    return url[1]


def validate_pair(pair):
    model = pair["model"]
    require(MODEL.fullmatch(model) and model != "DSLR-A100", "unsupported Sony model")
    train, holdout = pair["train"], pair["holdout"]
    require(validate_capture(train) != validate_capture(holdout), "repeated catalog ID")
    for key in ("sample", "sha256", "scene"):
        require(train[key].strip().lower() != holdout[key].strip().lower(), f"repeated {key}")


def validate_manifest(pairs):
    require(isinstance(pairs, list) and 1 <= len(pairs) <= MAX_PAIRS, "invalid batch size")
    models = set()
    for pair in pairs:
        validate_pair(pair)
        require(pair["model"] not in models, "only one fixed pair per model per batch")
        models.add(pair["model"])


def check_settings(settings):
    require(isinstance(settings, dict), "missing settings evidence")
    for tag, value in settings.items():
        require(str(value).strip().lower() in SETTINGS[tag], f"unsuitable {tag}: {value}")


def active_settings(meta, model):
    require(
        meta.get("IFD0:Make") == "SONY" and meta.get("IFD0:Model") == model,
        "ARW make/model does not match manifest",
    )
    settings = {tag: meta[tag] for tag in SETTINGS if tag in meta}
    check_settings(settings)
    return settings


def check_preview_metadata(meta):
    require(isinstance(meta, dict), "missing preview metadata")
    require(meta.get("IFD0:Orientation", 1) == 1, "unsupported preview orientation")
    require(meta.get("ExifIFD:ColorSpace", 1) == 1, "unsupported preview colour space")
    require(not any(tag.startswith(("ICC_Profile:", "ICC-header:")) for tag in meta), "unverified preview ICC profile")


def preview_metadata(jpeg, exiftool):
    with tempfile.NamedTemporaryFile(suffix=".jpg") as f:
        f.write(jpeg)
        f.flush()
        [meta] = json.loads(run([
            exiftool, "-j", "-G1", "-n", "-a", "-IFD0:Orientation",
            "-ExifIFD:ColorSpace", "-ICC_Profile:all", f.name,
        ]))
    meta.pop("SourceFile", None)
    check_preview_metadata(meta)
    return meta


def independent(a, b):
    require(
        SHA.fullmatch(a["jpeg_sha256"]) and SHA.fullmatch(b["jpeg_sha256"]),
        "missing embedded JPEG hashes",
    )
    require(a["jpeg_sha256"] != b["jpeg_sha256"], "repeated embedded JPEG")
    require(not a.get("date") or a.get("date") != b.get("date"), "repeated capture timestamp")


def usable(rows, neutral):
    require(
        neutral is not None and len(neutral) == 3
        and all(math.isfinite(v) and v > 0 for v in neutral),
        "no valid as-shot white balance",
    )
    require(bool(rows), "no sampled blocks")
    masked, interior, clipped = [], 0, 0
    for col, row, cam, jpeg, raw_clip, jpeg_clip in rows:
        require(all(math.isfinite(v) for v in (*cam, *jpeg, raw_clip, jpeg_clip)), "invalid block")
        u, v = (col + 0.5) / fit.COLS, (row + 0.5) / fit.ROWS
        bad = raw_clip > 0 or jpeg_clip >= JPEG_CLIP
        if min(u, v, 1 - u, 1 - v) >= fit.MARGIN:
            interior += 1
            clipped += bad
        masked.append((col, row, cam, jpeg, float(bad)))
    require(interior and clipped * 3 <= interior, "too much RAW or JPEG clipping")
    usable_blocks = fit.usable(masked, neutral)
    require(len(usable_blocks) >= fit.MIN_BLOCKS, "too few usable blocks")
    return usable_blocks


def metrics_ok(metrics):
    blocks = metrics["blocks"]
    median, p90, spread = (metrics[k] for k in ("median_de", "p90_de", "chroma_spread"))
    require(
        type(blocks) is int and blocks >= fit.MIN_BLOCKS
        and all(math.isfinite(v) for v in (median, p90, spread))
        and 0 <= median <= fit.MAX_MEDIAN_DE and median <= p90 <= MAX_P90_DE
        and spread >= fit.MIN_CHROMA_SPREAD,
        "insufficient colour or excessive chroma error",
    )


def score(matrix, samples):
    xs = [[v / sum(x) for v in x] for x, _ in samples]
    ts = [[v / sum(t) for v in t] for _, t in samples]
    median, p90, spread = fit.chroma_error(matrix, xs, ts)
    metrics = {
        "blocks": len(samples), "median_de": median, "p90_de": p90, "chroma_spread": spread,
    }
    metrics_ok(metrics)
    return metrics


def run(args, **options):
    return subprocess.run(args, check=True, capture_output=True, timeout=120, **options).stdout


def sample_blocks(raw, jpeg, tool):
    with tempfile.NamedTemporaryFile(suffix=".jpg") as f:
        f.write(jpeg)
        f.flush()
        lines = run([tool, "--sony", str(raw), f.name, str(fit.COLS), str(fit.ROWS)], text=True)
    head, *blocks = lines.splitlines()
    label, *values = head.split()
    require(label == "neutral", "invalid block sampler header")
    neutral = None if values == ["none"] else [float(v) for v in values]
    rows = []
    for line in blocks:
        col, row, *v = line.split()
        require(len(v) == 8, "Sony sampler must return RAW and JPEG clip fractions")
        v = list(map(float, v))
        rows.append((int(col), int(row), v[:3], v[3:6], v[6], v[7]))
    return usable(rows, neutral)


def preset(meta, name):
    key = f"SR2SubIFD:WB_RGBLevels{name}"
    if key not in meta:
        return None
    r, g, b = [float(v) for v in str(meta[key]).split()]
    require(all(math.isfinite(v) and v > 0 for v in (r, g, b)), f"invalid {name} white balance")
    return [g / r, 1.0, g / b]


def read_capture(sample, model, root, tool, exiftool):
    raw = (root / sample["sample"]).resolve(strict=True)
    require(raw.parent == root and raw.is_file(), "sample must be inside the corpus directory")
    require(0 < raw.stat().st_size <= MAX_RAW_BYTES, "sample exceeds the RAW size limit")
    with raw.open("rb") as stream:
        require(hashlib.file_digest(stream, "sha256").hexdigest() == sample["sha256"], "catalog hash mismatch")
    tags = [
        "IFD0:Make", "IFD0:Model", DATE, *SETTINGS,
        "SR2SubIFD:WB_RGBLevelsDaylight", "SR2SubIFD:WB_RGBLevels3200K",
    ]
    [meta] = json.loads(run([exiftool, "-j", "-G1", *("-" + t for t in tags), str(raw)]))
    settings = active_settings(meta, model)
    jpeg = run([exiftool, "-b", "-IFD0:PreviewImage", str(raw)])
    require(
        0 < len(jpeg) <= MAX_JPEG_BYTES and jpeg.startswith(b"\xff\xd8"),
        "missing or oversized embedded preview",
    )
    evidence = sample | {
        "date": meta.get(DATE),
        "jpeg_sha256": hashlib.sha256(jpeg).hexdigest(),
        "settings": settings,
        "preview_metadata": preview_metadata(jpeg, exiftool),
    }
    return evidence, meta, jpeg, raw


def fit_pair(pair, root, tool, exiftool):
    model = pair["model"]
    train, meta, train_jpeg, train_raw = read_capture(pair["train"], model, root, tool, exiftool)
    holdout, _, holdout_jpeg, holdout_raw = read_capture(pair["holdout"], model, root, tool, exiftool)
    independent(train, holdout)
    daylight = preset(meta, "Daylight")
    require(daylight is not None, "no recorded daylight white balance")
    train_blocks = sample_blocks(train_raw, train_jpeg, tool)
    holdout_blocks = sample_blocks(holdout_raw, holdout_jpeg, tool)
    matrix, _ = fit.fit(train_blocks)
    training_metrics = score(matrix, train_blocks)
    holdout_metrics = score(matrix, holdout_blocks)
    matrices = [(9, fit.color_matrix(matrix, daylight, 9))]
    if (tungsten := preset(meta, "3200K")) is not None:
        candidate = matrices + [(24, fit.color_matrix(matrix, tungsten, 24))]
        if fit.reads_back(candidate):
            matrices = candidate
    evidence = {
        "make": "SONY", "model": model, "sample": train["sample"],
        "train": train, "holdout": holdout,
        "training_metrics": training_metrics, "holdout_metrics": holdout_metrics,
        "illuminants": [light for light, _ in matrices],
        "matrices": [values for _, values in matrices],
    }
    require(qualified(evidence), "invalid rounded calibration")
    return evidence


def qualified(row):
    """Only these Sony rows are eligible for the generated JPEG matrix table."""
    try:
        require(row["make"] == "SONY" and not row.get("aliases"), "invalid Sony fit identity")
        validate_pair(row)
        train, holdout = row["train"], row["holdout"]
        require(train["sample"] == row["sample"], "invalid Sony fit sample")
        independent(train, holdout)
        check_settings(train["settings"])
        check_settings(holdout["settings"])
        check_preview_metadata(train["preview_metadata"])
        check_preview_metadata(holdout["preview_metadata"])
        metrics_ok(row["training_metrics"])
        metrics_ok(row["holdout_metrics"])
        lights, matrices = row["illuminants"], row["matrices"]
        require(lights in ([9], [9, 24]) and len(lights) == len(matrices), "invalid illuminants")
        for values in matrices:
            require(len(values) == 9 and all(math.isfinite(v) for v in values), "invalid matrix")
            fit.invert([values[:3], values[3:6], values[6:]])
        return True
    except (ValueError, KeyError, TypeError, ArithmeticError):
        return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--exiftool", default="exiftool")
    parser.add_argument("manifest", type=Path, nargs="?")
    parser.add_argument("corpus", type=Path, nargs="?")
    parser.add_argument("sampler", type=Path, nargs="?")
    args = parser.parse_args()
    if args.self_check:
        check_admission()
        check_holdout()
        return 0
    if not (args.manifest and args.corpus and args.sampler):
        parser.error("manifest, corpus directory and compiled RAW block sampler are required")
    with args.manifest.open("rb") as stream:
        data = stream.read(MAX_MANIFEST_BYTES + 1)
    try:
        require(len(data) <= MAX_MANIFEST_BYTES, "manifest exceeds size limit")
        pairs = json.loads(data)
        validate_manifest(pairs)
    except (ValueError, KeyError, TypeError) as err:
        parser.error(str(err))
    root = args.corpus.resolve(strict=True)
    results = []
    for pair in pairs:
        try:
            results.append(fit_pair(pair, root, str(args.sampler.resolve()), args.exiftool))
        except (ValueError, OSError, subprocess.SubprocessError, ArithmeticError) as err:
            results.append({"model": pair["model"], "rejected": str(err)})
    print(json.dumps(results, indent=2, allow_nan=False))
    return 0


if __name__ == "__main__":
    sys.exit(main())
