# Proposal

## Why

Opening an OpenEXR file reads only its main image. Other parts and named channel
layers, which is how renderers store their passes, are listed to the user and
left out (#2068).

## What Changes

- Open each part, and each named `R`/`G`/`B` or `Y` channel group, as its own
  named 32-bit layer placed by its data window.
- Show the main image at the bottom and hide the others, so the canvas and a
  flattened save look as before.
- Keep reporting what is left out: data channels such as depth, object IDs and
  vectors, and images that cannot be opened.
- File > Save of a file with several layers opens Save As, as for any layered
  document in a flat format, so the file is not flattened unasked.
- Update PARITY P-FMT-21 and the ROADMAP entry.

## Capabilities

### Modified Capabilities

- `interop/openexr-file-io`: every image opens as a layer instead of the main
  one alone.

## Impact

`pictura-codec` (`openexr` reader), fixtures, tests, `PARITY.md` and
`ROADMAP.md`. No new dependency.
