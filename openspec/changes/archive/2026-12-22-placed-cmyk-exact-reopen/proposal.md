## Why

A raster placed into a CMYK document shows the colour its CMYK numbers decode to
through the document profile, but a save re-encoded the already-mapped
composite, and the profile round trip is not idempotent near the gamut edge:
pure red showed (228, 30, 22) before saving and (225, 38, 24) after a reopen
(#1962). The same re-encode also nudged the untouched pixels around a placement,
because the writer re-encoded all four plates as soon as any pixel changed. In
CS6 the CMYK numbers are the source of truth, so a reopen shows what the unsaved
document showed.

## What Changes

- Place into a CMYK document records the CMYK numbers of each colour it maps,
  next to the document's source state.
- The CMYK writer (composite and layer plates) emits a recorded encoding for a
  pixel whose working RGB it still decodes to, and keeps the retained plate of a
  pixel whose retained CMYK still decodes to the working RGB; every other pixel
  is re-encoded as before.
- The reopen scenario pins exact equality for an opaque placement and no drift
  across a second save.
- Blended pixels (soft edges, partial opacity, blend modes) are new colours and
  still re-encode. Paint, fill, and paste are out of scope.

## Capabilities

### Modified Capabilities

- `document/placed-cmyk-gamut`: a CMYK placement reads back exactly after a save.
