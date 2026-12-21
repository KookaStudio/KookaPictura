# Proposal

## Why

Issue #1331 closes the high-depth gap left by #615. Document extra channels
currently have an 8-bit working plane, so saving or loading a selection into a
16/32-bit document quantizes the channel to 8-bit, and editing a high-depth
alpha channel through selection operations loses the fractional samples that
PSD/PSB can carry. `Selection` itself is effectively 8-bit in CS6, but alpha
channels follow the document bit depth.

## What Changes

- Decide the depth model: document extra channels follow `Document` bit depth
  (8-bit, 16-bit `u16`, 32-bit `f32`); `Selection` remains an 8-bit coverage
  mask.
- Keep `Channel` as the 8-bit working plane. Retain native extra-channel
  samples in the document's source-plane store for 16/32-bit documents and keep
  them in sync through channel operations.
- Add document channel helpers and selection conversion/combine rules for
  high-depth channels, including Replace/Add/Subtract/Intersect at native
  precision and Selected Areas complement in the native domain.
- Extend Save/Load Selection, New Channel, Duplicate Channel, Transform
  Channel, channel sense toggle, and Delete Channel to preserve high-depth
  native samples.
- Ensure PSD and PSB read/write round-trip 16/32-bit extra channels exactly,
  and add independent `psd-tools` oracle coverage for native extra-channel
  bytes.
- Document the `Selection::to_channel` / `from_channel` high-depth semantics in
  code and the selection-channel capability spec.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/selection-channels`: adds high-depth document extra-channel storage,
  native selection conversion and combine semantics, and high-depth channel
  operation rules.
- `codec/psd-bit-depth`: adds high-depth PSD/PSB extra-channel round-trip and
  the `psd-tools` oracle requirement.

## Impact

- `pictura-core`: document extra-channel native sample helpers and sample
  range operations.
- `pictura-select`: high-depth selection sample conversion, native combine and
  complement helpers.
- `pictura-codec`: PSD/PSB high-depth extra-channel round-trip tests and
  `psd-tools` oracle.
- `pictura-app`: Save/Load Selection and Channels-panel operations maintain
  native samples; Rust bridge tests cover precision and undo.
- OpenSpec specs and parity/roadmap trackers updated for #1331.

## Out of Scope

- High-depth raster layer-mask destinations (the open layer-mask bit-depth
  question stays a follow-up).
- High-depth `Selection` storage or native-precision selection tools.
- High-depth extra channels in formats other than PSD/PSB.
