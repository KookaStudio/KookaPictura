# Proposal

## Why

PCX images cannot be opened and saved through the application's normal workflows. Historical PCX files use several distinct indexed, palette and planar layouts that need explicit support and safe handling.

## What Changes

- Add a budgeted, Qt-independent PCX decoder for standard monochrome, indexed, grayscale and truecolor layouts, including historical palette conventions and scanline RLE.
- Add deterministic PCX output and integrate it with open, place and save workflows, documenting conversions and the handling of ambiguous vendor extensions.
- Cover formats using independently characterized fixtures, malformed input, round trips and workflow checks; update the roadmap and parity tracker.

## Capabilities

### New Capabilities

- `codec/pcx-format`: PCX decoding, encoding, safety and conversion semantics.

### Modified Capabilities

- `interop/image-import`: recognize PCX and decode it in the engine for image workflows.

## Impact

`pictura-codec`, application import and save routing, fixture generation, tests and coverage trackers. No new dependency is planned.
