## Why

Placing a colour image into a Grayscale document rendered its red channel as
the gray channel: the shared raster-layer helper always wrote RGB planes `0`,
`1`, `2`, and a Grayscale document reads only plane `0`. The same helper backs
Place (as an embedded smart object), Merge Visible and Stamp, PDF import, and
Load Files into Stack, so each of them took the red channel too. Issue #806
asks that the placed pixels be converted to the document's mode in one place.

## What Changes

- The shared helper takes the document's working mode. A Grayscale document
  gets one gray plane holding the Rec. 601 luma of each pixel (the rule
  `Image > Mode > Grayscale` falls back to without a working Gray profile),
  plus alpha.
- Every other working mode keeps RGB planes. CMYK and Lab documents keep RGB
  working planes on their layers and encode them into their plates at save;
  tests pin that a placed colour shows as itself and saves into the plates.
- The embedded smart-object payload Place authors for a Grayscale document
  holds the luma too.

## Capabilities

### New Capabilities

- `document/placed-raster-mode`: the planes a placed RGBA raster gets in each
  document mode, and how they save.
