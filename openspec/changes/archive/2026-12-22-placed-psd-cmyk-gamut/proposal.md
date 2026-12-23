## Why

A PSD or PSB placed into a CMYK document showed its colours unmapped by the
document's CMYK profile (#1964): pure red showed `(255, 0, 0)`, while the same
colour placed as a raster showed the profile colour. #1958 mapped a decoded
raster's pixels before embedding them, but a native placement embeds the
file's bytes as they are, and the renderer drew every embedded source without
the host document's mode. The same gap left a channel-less smart object
unmapped after Image > Mode > CMYK Color.

## What Changes

- Every embedded smart-object source rendered in a CMYK document is encoded
  and decoded through the document's CMYK profile (naive GCR without one), as
  the mode conversion shows existing layers. The source cache keys the mapping
  on the document's profile resource, so a profile change re-renders.
- File > Place no longer rewrites a raster's pixels before embedding them: the
  embedded bytes of a raster and of a PSD/PSB stay the file's colour, and the
  render shows the mapped colour. Place and Replace Contents record the CMYK
  numbers of each mapped source colour, so a save writes them back (#1962).
- Placements saved by #1963's build embedded already-mapped pixels; they now
  show one more profile round trip (pure red 228,30,22 -> 225,38,24).

## Capabilities

### Modified Capabilities

- `document/placed-cmyk-gamut`: the profile mapping moves from the embedded
  pixels to the render of every embedded source, and covers PSD/PSB placement.
