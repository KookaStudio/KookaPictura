# Tasks

## 1. Capture fixtures

- [x] 1.1 Add the fixed 7x5 asymmetric source tile, the capture protocol and
  `scripts/cs6_scripted_capture.py` under
  `crates/pictura-paint/tests/fixtures/cs6-scripted/`.
- [x] 1.2 Collect the thirteen CS6 exports from a real Photoshop CS6 install
  (five scripts plus plain baseline at 256x256 and 257x193; two Random runs at
  256x256) and record `capture-notes.md`.
- [x] 1.3 Run `python3 scripts/cs6_scripted_capture.py`, confirm the manifest and
  dimensions, and commit the `.png`, `.rgba`, `manifest.json` and notes.

## 2. Oracle

- [x] 2.1 Write `crates/pictura-paint/tests/scripted_oracle.rs` with the raw
  fixture loader, channel mean/spread, luminance and marker-map
  autocorrelation, a blurred pixel difference and no new dependency.
- [x] 2.2 Add the statistical envelope for Random Fill and the smoothed radial
  profile for Spiral, since their exact phase cannot be reproduced.
- [x] 2.3 Add the fixed-seed replay and colour-variance envelope cases named in
  the test plan.

## 3. Engine

- [x] 3.1 Replace the five approximation formulas with deterministic per-pixel
  layout samplers behind `BucketPaint::Scripted`, keeping the current fill
  transaction and bounded-work gate.
- [x] 3.2 Fit Brick, Cross Weave, Spiral and Symmetry placement, rotation and
  symmetry constants to the committed captures.
- [x] 3.3 Fit Random Fill placement/size/rotation distributions and any captured
  colour variance; keep the fixed seed.
- [x] 3.4 Update the existing scripted geometry, bounds and app tests for the new
  model without weakening their assertions.

## 4. Delivery

- [ ] 4.1 Run `cargo fmt --all`, the budgeted Clippy and nextest commands, and
  `bash scripts/verify-fast.sh`; record the counts. Local `fmt`, Clippy,
  `cargo test -p pictura-paint` and `scripts/check-test-plan.py` pass; the app
  integration test still needs the CI CMake/cxx-qt environment.
- [x] 4.2 Update `PARITY.md` (P-CLR-25) and `ROADMAP.md` for the shipped
  capture-fitted layouts.
- [ ] 4.3 `openspec validate exact-cs6-scripted-pattern-layouts --strict` and
  `openspec validate --all --strict`, then archive the change.
