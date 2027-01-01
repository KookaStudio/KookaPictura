## Why

CS6's Info panel readouts follow the Eyedropper's Sample Size and mark CMYK
values that the CMYK working profile cannot print
(`docs/02-ui-ux/panels/info-panel.md`, criteria 1 and 2). Kooka Pictura always
reads one pixel and shows no mark. Issue #1970 (child of #516).

## What Changes

- The pointer readouts and every color sampler show the average over the
  Eyedropper's current Sample Size, with the Eyedropper's edge clamping.
- Changing the Sample Size updates the readouts at once.
- Before/after pairs and 32-bit scene values are averaged over the same area.
- CMYK values of a color outside the CMYK working profile carry a `!`, decided
  by the Color Picker's gamut alert predicate.

## Capabilities

### New Capabilities

- `ui/info-sample-size-gamut`: sample-size averaging and the CMYK gamut mark in
  the Info panel.
