# Design: Dynamic Text on shapes and paths

## Model

`pictura_core::TextPath` gains `dynamic: Option<DynamicText>`:

```rust
pub enum DynamicShape { Circle, Arch, Bow, Path }
pub enum DynamicPosition { Above, Center, Below }
pub struct DynamicText { shape: DynamicShape, position: DynamicPosition, reverse: bool }
```

It is meaningful only for `TextPathKind::OnPath`. The path itself stays in
`subpath` for every shape, so rendering, transform, hit-testing, and the
`Txt2` fallback reuse the existing on-path code. The settings live on the path
rather than on `TypeSpec` because they cannot exist without one, and Free
Transform and reopening already carry `TextPath` whole.

## Preset paths (`pictura-render::type_dynamic`)

A preset path is generated in a frame: centre `c` and width `W`.

- Applying a preset to point, paragraph, or area type takes the layer rect's
  centre and width. On-path type (dynamic or not) takes the current path's
  bounding box centre and width; its layer rect holds the fitted glyphs' ink
  and would grow the frame on every switch. `W` is at least 16 px.
- **Circle**: a closed circle of diameter `W`, four cubic quarter arcs, first
  anchor at 9 o'clock, clockwise on screen.
- **Arch**: an open upper semicircle of radius `W/2` from the left end over the
  top to the right end, vertically centred on `c`.
- **Bow**: an open shallow arc over chord `W` with sagitta `W/6`, the same
  direction as Arch, vertically centred on `c`.

ponytail: CC's preset geometry is not published; these shapes are an
approximation. A rotated preset loses its rotation when the shape is switched.

## Auto-fit

The available length `L` is the circumference of a closed path and the length
from `start` to the end of an open one. A preset sets `start` to 0. Shaped
advances (with tracking and kerning) are linear in size, so the fitted size is
`s · 0.999 · L / advance(s)`, clamped to the panel's 1–1296 range. The factor
keeps the last glyph inside the overflow test's tolerance. Empty text keeps
its size.

`fit_dynamic(&TypeSpec) -> Cow<TypeSpec>` runs at the top of `layout_path`,
`placement`, and `caret_stops`, so a live session's preview, caret, and bounds
use the fitted size without the session's spec being rewritten. `type_content`
fits before authoring, so the stored `TySh`, the Character panel, and other
PSD readers see the fitted size.

ponytail: the fit uses the path length, not the offset baseline's length, so
Center and Below on a tight curve are slightly loose or tight.

## Position and direction

`layout_path` and `caret_stops` lay text along `subpath.reversed()` when
`reverse` is set, and add an offset along the path normal on top of Baseline
Shift: 0 for Above, `(ascent − descent) / 2` for Center, and `ascent` for
Below. The normal points to the right of travel, so a clockwise circle has
Above outside the ring, and Reverse puts upright text along its bottom.

## Applying and editing

`pictura_render::apply_dynamic(spec, Option<DynamicShape>) -> Option<TypeSpec>`:

- `None` clears `dynamic` and keeps the path and the last fitted size.
- `Circle`, `Arch`, or `Bow` builds the preset path. It clears `box_bounds`,
  resets `matrix` to identity and `start` to 0, and keeps any existing
  position and direction.
- `Path` needs an existing on-path path, which it keeps. Point, paragraph, and
  area type are refused.

Free Transform keeps the existing path transform. For a dynamic layer it
skips the √det size scale, since the fit recomputes the size.

## Bridge and UI

- `TypeSetting` gains `dynamic_shape` (0 none, 1 circle, 2 arch, 3 bow, 4 path),
  `dynamic_position` (0 above, 1 center, 2 below), and `dynamic_reverse`. They
  are filled by `placement_setting` and read by `text_path`, so a reopened type
  session keeps the layer dynamic through edits.
- `type_dynamic_commit(view, path, shape, position, reverse) -> bool` is
  declared in the Warp Text bridge (`type_tools/warp.rs`, keeping the bridge
  count within budget) and implemented in the plain module
  `type_tools/dynamic.rs`. It re-sets the layer and records one "Dynamic
  Text" state; false (no state) when refused or unchanged.
- The options-bar button (`optionsDynamicText`) pops a menu. The frame enables
  it with Warp Text, and On Path is enabled only for on-path type.
- `DynamicTextSection` (`panels/properties_dynamic_text.{h,cpp}`) is created
  by the Properties panel's layer page and shown for type layers only.
- The Character panel disables its size field when the layer's
  `dynamic_shape` is non-zero.
- `type_path_at` passes the selected layer's vector-mask paths to
  `path_hit_at`.

## PSD

`text_descriptor` appends `picturaDynamicText` (an Object with `shape` and
`position` as Long, and `reverse` as Bool) when the path is dynamic.
`type_layer_spec` decodes it lazily from `text_desc` (as warp is decoded) onto
an on-path `TextPath`. In `TextFrameSet`, an on-path curve whose last point
equals its first reopens closed, minus its closing segment.
