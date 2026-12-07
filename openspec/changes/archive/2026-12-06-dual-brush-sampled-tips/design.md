# Design: dual-brush-sampled-tips

## Carrying a sampled tip in a `Copy` config

`StrokeConfig` and `Dynamics` are `Copy` and are built once per stroke by
`tip_config` for every paint tool, the mask paths, and the panel preview.
Threading a sampled secondary tip beside them, as the primary sampled tip is
threaded, would touch every `begin_*` site and silently fall back to a round
tip wherever one is missed.

Instead `SampledTip::intern(key, decode)` keeps one leaked copy per key in a
process-wide map and returns `&'static SampledTip`; `DualBrushDynamics.sampled`
holds that reference, so the config stays `Copy`. The key is a hash of the
library row's native bytes, computed by the app, so a tip is decoded once
however often the C++ side rebuilds its `PaintTip`.

ponytail: interned tips are never freed. The ceiling is the distinct sampled
tips chosen as a secondary tip in one session, each the size of its coverage
bytes.

## The secondary stamp

A round secondary tip is unchanged. A sampled one is scaled so its longer side
spans the secondary Size, exactly as the primary sampled tip is, and its reach
for the "stamps near this dab" query grows by √2 for the same reason. Hardness
does not apply to it.

Flip sets the secondary `TipParams.flip_x`, so a sampled stamp is mirrored
about its vertical axis. A round tip is symmetric, so Flip leaves it unchanged.
ponytail: CS6 does not document Dual Brush Flip; mirroring left↔right is the
owner's choice, not a measured behaviour.

## Panel

The Dual Brush tip combo holds the round tips, then each Brushes library row
that is not a built-in (`values.index` absent) and carries native bytes. The
list is rebuilt when the store's Brushes list changes and whenever the
dynamics refresh. If the persisted tip is no longer in the library, it stays
listed under its saved name so the selection is not lost.

Choosing a sampled row stores its bytes and name and sets Size to the row's
`size` value, as the primary picker does. Choosing a round tip clears them.
Use Sample Size is enabled only for a sampled tip, and sets Size to the
sample's longer side, read back from `intern_brush_tip`.

## Persistence

`dualTip` is written as base64 and `dualTipName` and `dualFlip` as plain
values. An unreadable `dualTip` decodes to no key, and the stroke uses the
round tip at the stored Size.
