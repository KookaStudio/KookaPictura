# Tasks

## 1. Tests and fixtures

- [x] 1.1 Add generated indexed, EHB, HAM6 and HAM8 ILBM fixtures plus hand-characterized indexed, uncompressed, mask, transparent-color, default-palette, malformed and unsupported tests.
- [x] 1.2 Add indexed, grayscale, RGB exact/quantized, transparency, dimension, determinism and atomic-save writer tests.
- [x] 1.3 Add IFF probe, Open/Place/Open As, Save/Save As/Copy, conversion cancellation, failure and route tests; retain the explicit manual row for external desktop interoperability.

## 2. Codec and workflows

- [x] 2.1 Implement budgeted IFF ILBM decoding with BMHD/CMAP/CAMG/BODY, ByteRun1, masking, EHB and HAM6/HAM8, retaining indexed data for Open and Save.
- [x] 2.2 Implement deterministic indexed ILBM output with exact/adaptive palettes, grayscale, white compositing and dimension limits.
- [x] 2.3 Integrate probe, Open, Open As, Place and save routing with conversion disclosure and atomic output.
- [x] 2.4 Update roadmap and parity with the supported IFF scope and consistent totals.

## 3. Integration

- [x] 3.1 Run the codec and Qt tests, validate the specs and guards, and archive the change.
