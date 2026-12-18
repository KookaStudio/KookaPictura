# Design

## Context

The working model is RGB. A CMYK or Lab document keeps its source mode and
source-mode planes in `Document::source`: CMYK has four planes (C, M, Y, K),
Lab has three (L, a, b). The Histogram panel currently reads the working RGB
composite and assumes the RGB channel layout.

## Decisions

### Source-mode plates

A new helper in `histogram/` determines whether the document's source mode is
CMYK or Lab and reads the retained source planes:

- The retained color planes are used for Entire Image when their forward
  conversion still equals the working RGB composite, matching the save writer's
  staleness rule.
- A stale retained store, or a layer-scoped Source, is re-encoded from the
  working RGB with the document's CMYK profile (or the profile-free inverse) or
  `rgb_to_lab`.
- Cached reads reduce each source plate with the same 2x2 pyramid rule as extra
  channels; uncached reads use the native depth (8-bit 256 levels, 16-bit 65,536
  levels). The working composite still supplies alpha skipping and the Rec. 601
  Luminosity plane.

### Bin layout

The encoded header keeps `[levels, extras, pixels, cache_level]`; `extras` is
the number of extra channels after the mode's color planes. The color planes
are:

- RGB/Gray: red, green, blue, luminosity (four planes, unchanged).
- CMYK: cyan, magenta, yellow, black, luminosity (five planes).
- Lab: lightness, a, b (three planes).

The C++ panel derives the color-plane count from `channels_mode` (the source
mode), so existing RGB payloads are unchanged. Composite sums the RGB color
planes (three) or CMYK plates (four); Colors overlays the same planes in their
hues.

### Channel menu

The Channel menu reads `channels_mode` instead of the working
`documentMode`:

- CMYK: Composite, Cyan, Magenta, Yellow, Black, Luminosity, Colors, default
  Colors.
- Lab: Lightness, a, b, default Lightness.
- RGB and Gray keep the existing entries.

Extra channels are offset after the mode's color-plane count. All Channels View
shows three plots for RGB/Lab, four for CMYK, and one for Gray.

## Risks

- A CMYK profile conversion in the histogram fallback uses the save writer's
  default conversion options rather than the open/convert dialog options.
- 16-bit CMYK/Lab source plates are binned from the retained native store; an
  edited 16-bit source-mode document falls back to widened 8-bit encoded plates.
