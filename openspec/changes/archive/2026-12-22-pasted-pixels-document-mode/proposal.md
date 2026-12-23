## Why

Pasting a colour image into a Grayscale document wrote its R, G, and B into
planes `0`, `1`, and `2`. A Grayscale document reads only plane `0`, so the
pasted image rendered its red channel as gray. Issue #1960 reports this; it is
the #806 symptom on the paste path, which #1957 did not cover.

## What Changes

- `paste_clip` (Paste, Paste Into, Paste Outside, and a paste from another
  application) builds its layer through the same helper as a placed raster, so
  its colour planes follow the document's working mode: one Rec. 601 luma
  plane for Grayscale, the RGB planes otherwise.

## Capabilities

### Modified Capabilities

- `document/placed-raster-mode`: pasted pixels follow the document mode like
  placed ones.
