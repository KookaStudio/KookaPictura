## Context

The dialog has its own slider widgets (`AcrSlider`, `AcrRangeSlider`) and stylesheet rules, so the changes stay inside it.

## Decisions

- **Colours come from theme tokens**, so every family and brightness level follows. The strip and inactive tabs use `surface-header` (the dock group strip), the selected tab uses `surface-tab-active`, the panel uses `surface-panel` (Properties and Adjustments), and separators use `border-panel`, which is that surface one shade darker. The issue's "workspace gray" was confirmed as the panel gray, not the empty canvas colour.
- **The `+` depends on the field's range.** A field whose minimum is below zero shows it. Temperature in kelvin, Sharpening Amount, Hue and Scale cannot be negative and stay unsigned. This was confirmed for the issue.
- **One field class.** `AcrValueField` is a `QDoubleSpinBox` that adds the sign and the selection on click. Sliders and the tool options use it. The preview's zoom box is a line edit and shares only the click behaviour.
- **A click selects on release, unless the press dragged out a selection**, so part of a value can still be selected with the mouse.
- **The track outline sits on whole pixels.** It was a 1 px pen centred on the pixel edge, which antialiased across 2 px. Insetting it by half a pixel gives a 1 px line and takes 2 px off the drawn height, from 8 to 6.
- **The column width is a size hint, not a fixed width.** It is 320 px at 100% UI scale and grows if the contents need more, so long translations are not clipped. The scroll area reports its panel's minimum width for this, which Qt's own does not.

## Risks / Trade-offs

- A range slider (Purple Hue, Green Hue) has a `lo / hi` label and no numeric field, so pressing it still focuses the slider itself.
- Pressing a slider takes keyboard focus from the preview until the user clicks elsewhere. The issue asks for this.
