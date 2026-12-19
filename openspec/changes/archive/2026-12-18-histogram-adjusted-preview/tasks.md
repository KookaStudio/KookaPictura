# Tasks

## 1. Regression coverage

- [x] 1.1 Write the Rust case `histogram_read_encodes_original_planes` in `histogram/tests.rs`.
- [x] 1.2 Write the Qt cases `adjustmentDialogPreviewsBothHistograms`, `adjustmentDialogCancelRestoresOriginal`, `propertiesEditPreviewsBothHistograms`, and `propertiesEditCommitAndCancelEndPreview` in `tst_histogram_panel.cpp`.

## 2. Rust histogram bridge

- [x] 2.1 Add the `Read` result with original bins, extend the encoding header with `has_original`, and append the original planes.
- [x] 2.2 Detect the adjustment dialog filter preview and the Properties adjustment display preview, restore the pre-preview document, and compute both bin sets without the display snapshot; force the adjusted source-mode read off retained plates.
- [x] 2.3 Bump the content revision when an adjustment preview cancels so a stale preview read cannot land.

## 3. Qt panel

- [x] 3.1 Parse the original planes and track the preview state in `HistogramPanel`.
- [x] 3.2 Draw the original background series behind the adjusted series for the topmost and All Channels plots, keeping adjusted statistics.
- [x] 3.3 Add the background-series draw mode to `HistogramView` and the panel test hooks.

## 4. Trackers

- [x] 4.1 Update PARITY P-PAN-08, ROADMAP #1890, and parity gap PAN-7.

## 5. Build and verify

- [x] 5.1 Build once, run the new Rust and Qt cases, then `scripts/verify-fast.sh`.
- [x] 5.2 Archive the change with `openspec archive histogram-adjusted-preview`.
