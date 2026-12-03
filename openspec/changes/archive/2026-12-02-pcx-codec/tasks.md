# Tasks

## 1. Tests and fixtures

- [x] 1.1 Add generated Pillow RGB/indexed fixtures and hand-characterized indexed, palette, RGB, malformed-input and fourth-plane tests.
- [x] 1.2 Add indexed, grayscale, low-bit, RGB, dimension, determinism and atomic-save writer tests.
- [x] 1.3 Add PCX probe, Open/Place/Open As, Save/Save As/Copy, cancellation, failure, fallback, malformed and first-frame tests; retain explicit manual rows for the unbounded decoded-allocation case and external desktop interoperability.

## 2. Codec and workflows

- [x] 2.0 Record the selected compatibility rules and their independent-oracle limitations.
- [x] 2.1 Implement budgeted PCX header, palette, pixel and scanline decoding and retain indexed/gray data for Open and Save.
- [x] 2.2 Implement deterministic PCX output and conversion handling with lossless low-bit choices and stride-specific limits.
- [x] 2.3 Integrate probe, Open, Open As, Place and save routing with conversion disclosure and atomic output.
- [x] 2.4 Update roadmap and parity with precise supported scope and consistent totals.

## 3. Integration

- [x] 3.1 Complete the final source review and confirmed fixes, then archive the change.
- [x] 3.2 Record that builds, tests, formatting and gates are deferred at the user's request; list manual scenarios for the reviewer.
