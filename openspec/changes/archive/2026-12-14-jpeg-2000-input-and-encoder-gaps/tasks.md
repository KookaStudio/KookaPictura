# Tasks

## 1. Tests and test plan

- [x] 1.1 Write `test-plan.md` for every scenario in the delta.
- [x] 1.2 Add refusal regression tests for nonzero origin, 4:2:2 and 4:2:0 subsampling, signed colour and alpha samples, and SYCC/CMYK/CIELab colour.
- [x] 1.3 Add a codec test that selects Reversible and Irreversible independently of Lossless and checks the COD transform byte and round trip.
- [x] 1.4 Add a Qt test that selects the irreversible transform while Lossless is checked and checks the saved codestream.

## 2. Codec

- [x] 2.1 Map `jpeg2000_wavelet` 1/2 to reversible/irreversible and 0 to `!lossless` in the writer.
- [x] 2.2 Keep the retained-codestream and indexed paths on their existing automatic behavior.

## 3. Application and docs

- [x] 3.1 Stop forcing and disabling the irreversible wavelet item in the options dialog when Lossless is checked.
- [x] 3.2 Update PARITY P-FMT-22 and the ROADMAP JPEG 2000 line.

## 4. Integration

- [x] 4.1 Run fmt, clippy, the codec and Qt JPEG 2000 suites and the gates; validate and archive the OpenSpec change.
