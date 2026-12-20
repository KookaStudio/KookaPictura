# Design

## Context

See `proposal.md`. The current pieces that shape the implementation:

- `pictura_core::Channel` is `{ id, data: Plane<u8> }`, shared by layer channels
  and document extra channels.
- `Document.source.planes` (`SourcePlanes`) already retains native-depth samples
  as a flat planar store: composite colour channels followed by document extra
  channels. `read_psd` fills it for 16/32-bit reads; `write_psd` re-emits a
  retained plane when narrowing it reproduces the current 8-bit plane, else
  widens the 8-bit plane.
- Crop, resize, canvas resize, orientation, rotation, ICC and depth conversions
  already transform the stacked planes in `SourcePlanes`, including the trailing
  extra-channel planes.
- `Selection` is an 8-bit tiled coverage mask. `Selection::combine` defines
  Replace/Add/Subtract/Intersect in 8-bit coverage space.

## Goals / Non-Goals

**Goals:**

- Document extra channels follow the document bit depth (8/16/32).
- Keep `Channel` 8-bit and `Selection` 8-bit; do not ripple `Samples` through
  every layer-channel consumer.
- Preserve fractional native coverage when selection operations edit a
  high-depth channel.
- Keep one source of truth for native extra-channel samples: `SourcePlanes`.
- PSD and PSB round-trip native extra-channel bytes, verified by `psd-tools`.

**Non-Goals:**

- High-depth layer-mask destinations.
- High-depth `Selection` or selection tool coverage.
- Native high-depth alpha channels in non-PSD formats.
- Native precision for arbitrary paint/fill edits to a document channel; those
  keep the existing widening fallback when the working plane no longer matches
  the retained native plane.

## Decisions

### 1. Extra channels follow document depth; Selection stays 8-bit

`Document.channel_native_depth()` maps a 16-bit document to `Sixteen`, a
32-bit document to `ThirtyTwo`, and every other depth to `Eight`. A 16-bit
channel stores `Samples::U16`, a 32-bit channel stores `Samples::F32`; 8-bit
channels continue to use `Channel.data` as the only storage.

`Selection` remains the 8-bit coverage mask. The conversion boundary widens an
8-bit selection to native samples for storage (`v * 257` at 16-bit, `v / 255`
at 32-bit) and narrows native samples back to 8-bit with the shared
`Samples::narrow_to_u8` rule (`u16 >> 8`, `clamp(trunc(f32 * 256), 0, 255)`).

Alternative rejected: making `Selection` high-depth. CS6 selections are
effectively 8-bit, and every selection tool, combine path and contour consumer
assumes `u8`.

### 2. Native extra-channel samples live in `SourcePlanes`

`SourcePlanes` is already the retained native store for the composite colour
planes and document extra channels, and the geometry/colour/depth conversions
already move the trailing extra planes with the document. Adding a second
document field would duplicate storage and require synchronising every
conversion path.

New `Document` helpers locate, replace, append and remove extra-channel planes
inside `SourcePlanes` at the native offset (`out_color_channels`; 0 for owned
Multichannel plates, 4 for CMYK sources, 3 for Lab sources, else the working
colour count). They also keep `Document.channels[index].data` equal to the
narrowed native plane. When a high-depth document has no `SourcePlanes` store
(e.g. a high-depth layered file without a real merged image), the helper builds
one with zero colour placeholders plus the extra planes; the writer's existing
narrowing check still re-encodes any colour plane whose retained placeholder
does not match the working composite.

Alternative rejected: adding a parallel `Document.native_channels` field.
It would diverge from the existing source-plane conversions and duplicate the
extra-channel bytes on read.

### 3. Selection conversion and combine at native precision

`pictura-select` adds:

- `Selection::to_channel_samples(depth)` — widen 8-bit coverage to native
  samples.
- `Selection::from_channel_samples(samples, width, height)` — validate length
  and narrow to 8-bit coverage.
- `combine_native_samples(base, incoming, op)` — combine widened incoming
  coverage into native base samples with the same algebra as `Selection::combine`:
  Replace = incoming; Add = max; Subtract = max(base - incoming, 0); Intersect =
  round(base * incoming) at the sample scale (`u16` divides by 65535, `f32`
  multiplies in unit space).
- `complement_native_samples(samples)` — `65535 - v` for `u16`, `1.0 - v` for
  `f32`.

The 8-bit `to_channel` / `from_channel` stay the working-plane conversions and
document that high-depth documents use the native helpers. Loading from a
Selected Areas high-depth channel complements the native samples before
narrowing so the canonical coverage is narrowed once.

Alternative rejected: narrowing a high-depth channel to 8-bit, combining, then
widening. That would lose fractional coverage on every Save Selection into an
existing channel.

### 4. Channel operations keep the native plane in sync

- Save Selection to a new channel: widen the selection to the document depth
  and append the native plane.
- Save Selection into an existing channel: read the native plane, combine at
  native precision (complementing around the operation for Selected Areas), and
  write it back. One history state; metadata snapshots carry the native store so
  undo restores it.
- New Channel: append a zero native plane at the document depth.
- Duplicate / drag channel: uses the 8-bit selection transfer path, so the new
  destination channel is widened to its document depth.
- Transform Channel: shift native samples by the same integer offset.
- Channel Options sense toggle: complement the native plane, not only the
  8-bit plane.
- Delete Channel: remove the native plane at the channel's index.
- Load Selection: narrow the native plane (after Selected Areas complement) to
  an 8-bit selection; Invert and the load combine stay 8-bit.

### 5. Codec round-trip and oracle

The reader already decodes extra channels at the document depth into
`SourcePlanes`. The writer already re-emits a retained extra plane when its
narrowing matches the working channel bytes, and widens otherwise. The new
tests cover 16-bit and 32-bit extra channels in PSD and PSB, an edited native
extra channel that re-emits fractional samples, and a `psd-tools` oracle that
compares the decompressed native extra-channel bytes exactly. The oracle
self-skips when `psd-tools` is unavailable.

## Risks / Trade-offs

- [SourcePlanes metadata in every history state] -> native samples are shared
  by refcount until edited; this matches the existing treatment of retained
  native composite and layer stores.
- [Missing SourcePlanes on a high-depth document] -> helper creates zero
  placeholders for colour planes; the writer still re-encodes colour from the
  working composite, so only colour native precision is not recovered (the
  pre-existing behavior).
- [Other direct channel edits (fill, perspective warp)] -> they remain 8-bit
  working edits and fall back to widening on save; selection/channel commands
  named in this issue preserve native precision.

## Migration Plan

No data migration. Existing 8-bit documents are unchanged. High-depth documents
read the same way, now with channel helpers operating on the already-retained
native extra planes. Files written remain standard PSD/PSB at the source depth.
