# Tasks

## 1. Tests and test plan

- [x] 1.1 Write `test-plan.md` for every scenario in the delta.
- [x] 1.2 Rename the codec lossless tests and assert exact 8-bit and 10-bit round trips; add the 16-bit RGBA/alpha case.
- [x] 1.3 Tighten the Pillow interop and determinism tests to cover lossless output.
- [x] 1.4 Update `tst_avif` for the Lossless label and exact lossless round trips.

## 2. Codec

- [x] 2.1 Add `gamut-av1` (default features off) and `gamut-color` 3, with the lossless-only rationale.
- [x] 2.2 Add the gamut lossless encoder path and the `av1C` record, keeping rav1e for lossy.
- [x] 2.3 Update the encoder comments and the AVIF memory-gate note.

## 3. Application and docs

- [x] 3.1 Rename the dialog label, tooltip and header comment to Lossless.
- [x] 3.2 Update PARITY P-FMT-24 and the ROADMAP line.

## 4. Integration

- [x] 4.1 Run fmt, clippy, the codec tests, the Qt AVIF suite and the gates; archive the OpenSpec change. The AVIF codec and `tst_avif` suites pass; the local fast gate's unrelated environment-sensitive suites (structured logging, history log, visual asset cache, clone source overlay, GPU present cache and the ImageMagick oracle) still fail in this worktree.
