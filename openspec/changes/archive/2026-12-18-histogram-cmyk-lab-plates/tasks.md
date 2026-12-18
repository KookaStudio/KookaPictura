# Tasks

## 1. Regression coverage

- [x] 1.1 Write the Rust cases `histogram_cmyk_source_plates` and `histogram_lab_source_plates` in `histogram/tests.rs`.
- [x] 1.2 Write the Qt cases `cmykChannelMenu` and `labChannelMenu` in `tst_histogram_panel.cpp`.

## 2. Rust histogram bridge

- [x] 2.1 Add source-mode plate reading, staleness fallback, and encoding for CMYK and Lab in `histogram/`.
- [x] 2.2 Extend `Bins` with per-mode color-plane counts and bin CMYK/Lab plates, including cached reduction, 16-bit native reads, and the CMYK Luminosity plane.
- [x] 2.3 Expose the profile-free CMYK encoder needed by the fallback.

## 3. Qt panel

- [x] 3.1 Read `channels_mode` for the Channel menu and build the CMYK and Lab entries.
- [x] 3.2 Handle the CMYK/Lab plane layout in composite, Colors, statistics, plane hues, extras offsets, and All Channels plots.

## 4. Trackers

- [x] 4.1 Update PARITY P-PAN-08, ROADMAP #1891, and parity gap PAN-7.

## 5. Build and verify

- [x] 5.1 Build once, run the new Rust and Qt cases, then `scripts/verify-fast.sh`.
- [x] 5.2 Archive the change with `openspec archive histogram-cmyk-lab-plates`.
