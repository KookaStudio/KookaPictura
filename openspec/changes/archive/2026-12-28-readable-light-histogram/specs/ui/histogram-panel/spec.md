## ADDED Requirements

### Requirement: Histogram plots are legible in every theme

The Histogram panel SHALL draw every color channel and every neutral plot with
a contrast of at least 3:1 against the plot background in every theme. Where
color channels overlap, the plot SHALL brighten on a dark background and darken
on a light one. During an adjustment preview the original histogram SHALL be
visible against the background and fainter than the adjusted histogram.

#### Scenario: Plots stand out in every theme [hist_theme_contrast]

- **WHEN** the Colors channel or a neutral single channel is plotted in each theme
- **THEN** every plotted channel has at least 3:1 contrast against the plot background

#### Scenario: The original stays visible in every theme [hist_theme_preview]

- **WHEN** an original and an adjusted histogram are drawn together in each theme
- **THEN** the original differs visibly from the background and has less contrast than the adjusted one
