# Spec Delta

## ADDED Requirements

### Requirement: Filter Gallery preview canvas background

The Filter Gallery preview pane's background SHALL use the active theme's
`surface-canvas` token rather than the `border` token or `QPalette::Dark`, so
the empty canvas around the picture follows the workspace canvas colour. In
Business Class the preview canvas SHALL be dark gray (`#1f2125`), not yellow.

#### Scenario: Preview canvas uses the theme canvas token [fg_preview_canvas]

- **WHEN** Business Class is active and the Filter Gallery dialog is opened
- **THEN** the preview viewport background is the `surface-canvas` token
  (`#1f2125`) and the rendered corner of the viewport is that dark gray, not
  the yellow border colour
