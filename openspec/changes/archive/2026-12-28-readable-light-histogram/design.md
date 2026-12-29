## Context

`HistogramView` fills its plot with the `surface-input` token and draws the channels with `CompositionMode_Plus`. The Pictura Raw dialog and every Histogram panel view use it. Against the Light, Sand and Flamingo backgrounds the result has a contrast of 1.00 to 1.11.

## Decisions

- **Keep the theme's background.** A dark plot in every theme was the alternative. The light plot was confirmed for the issue, and it keeps the design-system rule that the background is the token.
- **Choose by background lightness, not theme family.** High contrast replaces the background of a light theme, so the family alone would pick the wrong blend.
- **Darken inks in the view.** Multiplying alone leaves green at 1.8:1 and the neutral plot colour lower still. The view scales each colour down only as far as it needs, so callers keep one set of hues.
- **One fill per series on a light plot.** In a plot narrower than 256 pixels the bars overlap, and multiplying a bar over its neighbour would leave dark stripes.

## Risks / Trade-offs

- The original histogram in an adjustment preview is translucent on purpose, so it stays below 3:1 in every theme.
