## Why

A colour image placed into a CMYK document showed differently before saving and
after a save and reopen (#1958). Image > Mode > CMYK Color keeps RGB working
planes and shows the colour its CMYK plates decode to, but Place embedded the
raw RGB pixels, so an out-of-gamut colour such as pure red showed unmapped
until the save encoded the composite through the CMYK profile. CS6 shows a CMYK
document's colour through its profile at all times.

## What Changes

- File > Place of a decoded raster into a CMYK document maps the pixels through
  the document's CMYK profile (encode, then decode) before it embeds them, the
  same rule Image > Mode > CMYK Color applies to existing layers. Without an
  embedded CMYK profile it falls back to the conversion's naive GCR rule.
- RGB, Grayscale, and Lab documents place as before. Other raster builders
  (Merge Visible, Stamp, PDF import, Load Files into Stack) and native PSD/PSB
  placement are out of scope.

## Capabilities

### New Capabilities

- `document/placed-cmyk-gamut`: the colour a raster placed into a CMYK document
  shows before and after a save.
