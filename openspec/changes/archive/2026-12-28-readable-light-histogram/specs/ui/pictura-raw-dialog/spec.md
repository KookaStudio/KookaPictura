## ADDED Requirements

### Requirement: The Raw histogram is legible in every theme

The Pictura Raw histogram SHALL draw its red, green and blue channels with a
contrast of at least 3:1 against the plot background in every theme. Where all
three overlap, the plot SHALL brighten on a dark background and darken on a
light one.

#### Scenario: Channels stand out in every theme [raw_dialog_histogram_contrast]

- **WHEN** the histogram shows an image in each theme
- **THEN** the red, green and blue channels each have at least 3:1 contrast against the plot background

#### Scenario: Overlaps follow the background [raw_dialog_histogram_overlap]

- **WHEN** the three channels overlap at one level in each theme
- **THEN** the overlap is lighter than every single channel on a dark background and darker than every single channel on a light one
