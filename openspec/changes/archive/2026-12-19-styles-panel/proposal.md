# Proposal

## Why

The Styles panel is a placeholder (parity gap PAN-4, #512). Layer style presets
can already be imported from `.asl` through the Preset Manager and applied from
the Layer Style dialog, but there is no dock panel to browse, apply, create,
delete or manage them. Styles also cannot be written back as `.asl`, and the
Styles list starts empty.

## What Changes

- Replace the placeholder with a Styles panel over the shared Styles preset
  list: rendered thumbnails, the five CS6 display modes, click to apply,
  `Shift`-click to add the effects to the current style, Create New Style,
  Clear Style, Delete and Rename, and the library fly-out menu.
- Drag a style from the panel onto a Layers panel row or onto a layer's pixels
  on the canvas to apply it (`Shift` at the drop adds instead of replacing).
- Add an Adobe `.asl` writer (version 2, `8BSL`, patterns sub-version 3) and
  offer it in Save Styles.
- Ship a small original default style set for first run and Reset Styles. It
  is Pictura content, not CS6's default library.
- Not in scope, as follow-ups: the Shape/Pen options-bar style picker, and
  storing Blending Options in a style preset ("Include Layer Blending
  Options").

## Capabilities

### New Capabilities

- `ui/styles-panel`: the Styles panel, its display modes, apply, append, drag
  apply, create, clear, delete, rename, defaults and library commands.

### Modified Capabilities

- `codec/preset-libraries`: adds Adobe styles library export.

## Impact

`pictura-codec` (preset library writer), `pictura-app` Rust bridge (style
presets, thumbnails, defaults) and Qt shell (panel, menu, drop routes), plus
tests and the parity/roadmap trackers. No new dependency.
