## Context

`ColorPanel` connects the foreground and background `ColorSwatchWidget`
`clicked` signals directly to `ColorState::openColorPicker`. The shared swatch
control is a `QPushButton`, which has no double-click signal.

## Decisions

- Connect `QPushButton::clicked` on each Color panel swatch only to
  `ColorState::setForegroundActive`, so a single click selects the active
  primary or secondary colour and refreshes the panel fields.
- Install `ColorPanel` as an event filter on both swatches and handle
  `QEvent::MouseButtonDblClick` for the left button by calling the same
  `openColorPicker` path as before. Consuming the double-click event prevents
  the button from treating it as another click.
- Add `tst_color_picker::colorPanelSwatchClickSelectsActive` and update the
  picker-opening test and the eyedropper/HDR fixtures to double-click the
  swatch.
