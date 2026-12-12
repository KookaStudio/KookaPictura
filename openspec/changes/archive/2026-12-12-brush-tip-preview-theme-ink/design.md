# Design: brush-tip-preview-theme-ink

## Context

The Rust paint bridge returns brush previews as RGBA8888 with white coverage on
a transparent layer. Three shell surfaces consume them:

- `BrushPanel::refresh` renders the engine's stroke preview.
- `BrushPresetPicker::tipIcon` renders the options-bar tip button, the picker's
  large preview, and every grid thumbnail.
- The picker's grid also draws a fixed light-grey size label under each tip.

The shell already derives icon ink from `Theme::tokenColor("icon")` for the
Brush panel's round tip presets and re-renders them on `PaletteChange` and
`StyleChange`. The engine previews did not follow that convention.

## Decisions

- Recolour in the shell, not the engine. `paint_tip.h` gains one inline helper,
  `brushPreviewInk`, that converts a preview to premultiplied ARGB and fills it
  with the theme ink under `CompositionMode_SourceIn`. The engine's alpha
  coverage stays the source of truth and the bridge signature is unchanged.
- Use the `icon` token for tip coverage and the `content` token for the grid's
  size labels, matching the existing tip-preset glyphs. Fall back to
  `QPalette::WindowText` when a token is unavailable before the application
  palette exists.
- Refresh on `PaletteChange` and `StyleChange`. `BrushPanel` redraws its preview
  next to its existing tip-icon refresh; `BrushPresetPicker` rebuilds the grid
  and its preview; `OptionsBar` re-runs the stored brush-tip button refreshers.

## Risks

- Rebuilding the picker grid on a palette change clears the current grid
  selection. The current preset name and the controller state still agree, and a
  live family switch is rare; preserving the row is not worth extra state.
- `QImage::pixelColor` unpremultiplies low-alpha edges, so tests read the most
  opaque pixel rather than an arbitrary anti-aliased one.

## Test Strategy

`tst_brush_dynamics::brushTipPreviewsFollowLightFamily` applies the dark family,
builds a main window, and checks the most opaque pixel of the panel preview, the
options-bar tip button, a static picker thumbnail, and a live grid thumbnail.
It then applies the light family, processes events, and checks all four turned
dark. `cleanup` restores the default family.
