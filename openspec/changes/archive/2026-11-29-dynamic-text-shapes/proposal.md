# Proposal: Dynamic Text on shapes and paths

## Why

`P-TYP-16` records CC's Dynamic Text on shapes and paths as missing (#1519).
Photoshop 27–28 lets a type layer take a Circle, Arch, or Bow shape, or flow
along any shape or path, with the type sized automatically to fill the shape
and kept live as the layer is edited. The Properties panel's Dynamic Text
section sets the shape, the text's position relative to the path (above,
centred on, or below it), and its direction. Ordinary type on a path and area
type already ship (#683), so this change builds on that path layout.

## What changes

- The four type tools' options bars gain a Dynamic Text menu button: None,
  Circle, Arch, Bow, and On Path. Circle, Arch, or Bow turns the current type
  layer (point, paragraph, or path type) into on-path type on a generated path
  of that shape. On Path keeps the layer's own path and is offered only for
  on-path type. None turns Dynamic Text off and leaves plain type on a path at
  the last fitted size. Each change records one "Dynamic Text" history state.
- Dynamic type is auto-fitted: its size is computed so the text fills the
  available path length, and is recomputed whenever the text, the character
  attributes, the shape, or the layer's geometry change. While Dynamic Text is
  on, the Character panel's size field is disabled.
- The Properties panel shows a Dynamic Text section for a type layer: Shape,
  Position (Above Path, Center, Below Path), and Reverse Direction. Each edit
  records one "Dynamic Text" state.
- Geometry changes reflow the type: Free Transform (including non-uniform
  scale) transforms the path and refits the size; switching between presets
  regenerates the path in the current path's bounding box.
- "Any shape": a Type click on the selected shape layer's path starts path type
  on that path (as on the Work Path or a saved path today), which On Path can
  then make dynamic. The text owns a copy of the path; the shape layer is not
  linked.
- PSD: the layer's path goes to `Txt2` `TextFrameSet` as for ordinary path
  type, so other readers see plain type on a path at the fitted size. A private
  `picturaDynamicText` object in the `TySh` text descriptor carries the shape,
  position, and direction, so Pictura reopens the layer dynamic. Closed on-path
  frames now reopen closed (they reopened open before).

## Capabilities

- Added: `tools/dynamic-text`.

## Impact

- `pictura-core`: `DynamicText` (shape, position, reverse) on `TextPath`;
  `Subpath::reversed`.
- `pictura-codec`: write and read `picturaDynamicText` in the text descriptor
  (`decode_dynamic_text`); a closed `TextFrameSet` curve reopens closed.
- `pictura-render`: a new `type_dynamic.rs` (preset paths, auto-fit, apply);
  `type_path.rs` lays text out on the reversed, offset path and the fitted
  size; `type_layer_spec` and `transform_type_layer` carry the settings;
  `path_hit_at` accepts the selected shape layer's paths.
- `pictura-app` bridge: `TypeSetting` gains the dynamic fields;
  `type_dynamic_commit` (declared in the Warp Text bridge, implemented in
  `type_tools/dynamic.rs`) commits a Dynamic Text change.
- `pictura-app` C++: the options-bar menu button, a `DynamicTextSection`
  in the Properties panel (new file, the panel being at its size cap), the
  Character panel's size gate, and a new `tst_dynamic_text` suite.

## Out of scope

- Block (the CC 26.8 auto-fitting text box with Word Gap and Line Gap):
  tracked in its own follow-up issue.
- Editing a type layer's path anchors with Direct or Path Selection (no
  "Type Path" row exists yet): its own follow-up issue. Geometry changes here
  are Free Transform and shape switches.
- A live link to the source shape layer: the text owns its path copy.
- Photoshop's own Dynamic Text encoding: undocumented and no CC-authored
  sample is available; Photoshop CC interop is a manual reviewer check.
- Exact CC geometry for the presets and the fit: approximated, see design.
