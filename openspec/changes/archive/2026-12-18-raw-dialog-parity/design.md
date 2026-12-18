# Design

## Context

Pictura Raw develops raw camera RGB colorimetrically to linear ProPhoto and
then sRGB. The DNG reader already reads the colour matrices, `AsShotNeutral`,
`BaselineExposure` and crop tags, but ignored `ProfileToneCurve` and applied
`BaselineExposure` after the ProPhoto clip. The shared Basic tone kernel added
a broad luminance band offset that lifted pure black. The dialog had eight
tabs, no toolbar, a fixed `resize(1100, 680)` and a constant title.

## Decisions

- Read DNG tag 50940 (`ProfileToneCurve`, FLOAT pairs) into `DngColor`, validate
  monotone 0..1 pairs, and apply it in linear ProPhoto after the exposure-scaled
  matrix and before crop/orientation/sRGB. Multiply linear values by
  `2^BaselineExposure` before the per-channel clip so negative exposure recovers
  highlights. Unknown/malformed profile curves are ignored rather than failing
  the open.
- Keep the Light kernel shared between Light and Pictura Raw, on CPU and in the
  WGSL shader. Shadows get a bell weight vanishing at black and mid-grey;
  Highlights get a smooth upper-range weight; Whites scale the top range; Blacks
  offset the bottom range. Pure black therefore stays black under a positive
  Shadows slider.
- Wrap the settings stack in a `QScrollArea` so the dialog can shrink to 90% of
  the main-window height on smaller screens. Derive the initial size from the
  host window and available screen geometry; keep the dialog resizable with
  its size grip.
- Set the title to `<filename> - <layer name>`. The Filter path passes the
  active document filename and selected layer name from the registrar; the raw
  open passes the file name and the new document's `Background` layer. Direct
  construction falls back to the view's layer and the photo-information name.
- Toolbar tools are declarative. Zoom/Hand/White Balance/Color Sampler are
  wired to the preview pane: click-to-zoom, drag-pan within the zoomed image,
  click-to-adjust Temperature/Tint and Custom white balance, and numbered color
  sample markers with a status readout. The remaining tools and rotate actions
  stay visible, disabled, with a tooltip naming the gap.
- Presets are built-in named settings over existing `crs:` keys, so they pass
  through the existing text/XMP codec. Snapshots store the encoded settings
  string in the dialog session. Both emit `settingsReplaced()`, and every
  `AcrPanel` reloads its standard controls from the map so the UI and preview
  stay in sync. User preset/snapshot file persistence stays out of scope.

## Risks and verification

- `ProfileToneCurve` is optional and camera-authored; the codec tests pin a
  synthetic curve and the existing neutral-grey tests pin no curve default.
- The tone-band change affects both Light and Pictura Raw and the GPU shader;
  CPU and shader formulas mirror each other, and the Rust tone-band regression
  test checks black endpoint and direction.
- The toolbar intentionally disables tools whose persistence models do not
  exist; their gap remains in `PARITY.md` and `ROADMAP.md`.
