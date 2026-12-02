## Approach

Use the existing spectral generator for suitable measured curves and the existing camera-JPEG chromaticity solver for approximations. The pinned rawtoaces dataset already covers the shipped models. The public Sony A7/A7 II and Alpha 1 measurement candidates lack established reusable licenses. Jiang and Butcher datasets are noncommercial under their public terms. Darktable's GPL-3.0-or-later chart profiles are promising measured candidates. They describe white-balanced RGB and need independent evidence of the mapping from Pictura's unbalanced RAW colour coordinates. Keep these profiles pending until that relationship can be established. Do not copy Adobe coefficients or use proxies without separate approval.

For JPEG fits, an operator prepares a local manifest from the raw.pixls.us catalog. Record one training and one independent holdout capture for each candidate, with catalog URL, per-file license, credited source, SHA-256 and reviewed scene identity. CC0 is the accepted raw.pixls.us license for this workflow. Different encodings, exposures or crops of one scene are insufficient. Compare shooting identifiers and visually inspect scenes during corpus preparation. Keep the 90-model issue snapshot independently of the changing live catalog.

The offline tool reads one explicitly named capture at a time, admits at most 12 camera pairs per run and caps sample size at 256 MiB. It uses ExifTool as an offline research tool to extract the Sony embedded JPEG, maker settings and documented white-balance multipliers. JPEGs with detectable creative styles, effects, non-sRGB rendering or adjusted colour controls are refused. Missing style metadata is represented by absent tags. Reject detected non-normal orientation, a non-sRGB colour space declaration or an unverified ICC profile in the embedded preview. Require exact Sony make and matching model on both captures before fitting. Reject identical raw hashes, preview hashes and available matching capture timestamps. Reject mismatched crop aspect or non-normal orientation. The Sony sampler counts clipped JPEG pixels in each block. Drop a block with any clipped RAW photosite or at least 1% JPEG pixels with any component at 0 or 255. Refuse captures with more than a third of interior blocks clipped this way. Require at least 60 usable blocks and at least 6 CIELAB chroma spread in each capture. Refuse non-finite data and degenerate matrices. Compare on all usable holdout blocks without trimming, with median chroma error at most 4 and p90 at most 10. Preserve the existing fit's temperature conventions and use the recorded Sony Daylight preset as EXIF Fine Weather (code 9, nominal 5500 K). Add EXIF ISO studio tungsten (code 24) only from an explicit 3200 K preset and only if the existing illuminant readback check passes.

The fit JSON stores provenance and observed metrics. The matrix generator prefers spectral rows, admits only evidence-bearing Sony JPEG fits, and writes the generated Sony rows to a separate file. A model without accepted evidence remains listed as uncovered. The holdout measures reproduction of the camera's rendering. It does not establish a colorimetric calibration or Photoshop parity.

Build the existing RAW block sampling example in the assigned lane before generating any matrix. Review fit evidence and run the corpus checks there before promoting any rows or updating shipping claims.

## Reproduction in the assigned lane

The pilot manifest names the inspected ILCE-6300 pair. Stage only its two files under the listed basenames. Download bounds, URLs and recorded catalog hashes are independent of the fit. Use the existing codec block sampling example with the repository build wrapper. ExifTool is an offline calibration dependency for published Sony tag interpretation and preview extraction. It is not a runtime dependency.

```bash
bash scripts/with-build-lock.sh -- cargo build --release -p pictura-codec --example raw_jpeg_blocks
python3 scripts/sony-raw-calibration.py openspec/changes/archive/2026-12-02-sony-raw-colour/pilot-manifest.json \
  /path/to/sony-pilot target/release/examples/raw_jpeg_blocks > /tmp/sony-pilot-results.json
python3 scripts/sony-raw-calibration.py --self-check
python3 scripts/gen-camera-matrices.py --self-check
bash scripts/with-build-lock.sh -- cargo test -p pictura-codec --example raw_jpeg_blocks
```

Record rejected results in the coverage inventory. For accepted results, review the provenance and metrics. Add the row provisionally to `scripts/sony-camera-jpeg-fits.json`, regenerate with the pinned inputs documented by `scripts/gen-camera-matrices.py`, and run the corpus develop check on both captures. Confirm that the test reports development for both paths, since the general corpus test also accepts unreadable files as skips. Keep the row only when both develop with a plausible as-shot temperature. Keep the same holdout during an assessment and retain rejected results. If a changed model must be assessed again after tuning, obtain a fresh holdout. Do not select repeated fits by their holdout score.
