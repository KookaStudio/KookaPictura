# Proposal

## Why

IFF images cannot be opened or saved through the application's normal workflows. The CS6 baseline IFF format is the Amiga ILBM interleaved bitmap, whose files use planar indexed pixels, Amiga display modes and ByteRun1 row compression that need explicit support and safe handling.

## What Changes

- Add a budgeted, Qt-independent IFF ILBM decoder for 1-8 bitplane indexed images, EHB, HAM6/HAM8, mask-plane and transparent-color alpha, and uncompressed or ByteRun1 BODY data.
- Add deterministic indexed ILBM output and integrate it with open, place and save workflows, disclosing quantization, white-matte and sRGB conversion.
- Cover the format with generated fixtures, malformed and unsupported input checks, round trips and workflow tests; update the roadmap and parity tracker.

## Capabilities

### New Capabilities

- `codec/iff-format`: IFF ILBM decoding, encoding, safety and conversion semantics.

### Modified Capabilities

- `interop/image-import`: recognize IFF and decode it in the engine for image workflows.

## Impact

`pictura-codec`, application import and save routing, fixture generation, tests and coverage trackers. No new dependency is planned.
