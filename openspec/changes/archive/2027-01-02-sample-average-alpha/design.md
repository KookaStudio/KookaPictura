## Context

`mean_argb` averages 8-bit pixels for the Eyedropper and the Info panel,
`mean_scene` averages 32-bit scene values, and `InfoPanel::previewColor`
averages the image Match Color previews with. All three sum straight RGB.

## Goals / Non-Goals

- Goals: one alpha-weighted rule in all three.
- Non-goals: averaging in linear light, and the Levels eyedroppers, which already
  weight by alpha and ignore a clear area.

## Decisions

- **Color is weighted by alpha.** The sum of color times alpha is divided by the
  sum of alpha. Opaque areas keep their values, and the 8-bit mean still
  truncates. No CS6 evidence exists, so the rule is an approximation.
- **Nothing visible reads as zero.** The Eyedropper already treats `0` as
  nothing sampled. This includes Point Sample on a transparent pixel that still
  holds a color.
- **Any visible pixel keeps alpha above zero.** The mean alpha of a few black
  pixels in a large clear area truncates to 0, which would read as nothing
  sampled, so it is at least 1.
- **Clear 32-bit samples are skipped.** An infinite value times zero alpha would
  make the mean NaN.

- **Match Color's preview image holds straight alpha.** It was premultiplied, and
  `QImage::pixel` returns the stored values, so a partly transparent preview read
  darker than the applied result, at Point Sample too. Undoing an 8-bit
  premultiplication loses the color of faint pixels, so the engine sends straight
  color and only the canvas gets a premultiplied copy.
- **A clear sample holds no ink.** The working profile prints black as rich
  black, so CMYK and Total Ink skip it at zero alpha and carry no gamut mark.

## Risks / Trade-offs

- The Eyedropper picks different colors near transparency than before.
