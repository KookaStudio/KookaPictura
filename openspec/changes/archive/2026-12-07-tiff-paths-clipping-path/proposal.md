# Proposal: tiff-paths-clipping-path

## Why

Follow-up to #521 (`codec/psd-path-resources`). The Paths panel can designate a
clipping path; a PSD saves it as image resource 2999 and EPS output clips to it.
TIFF output writes the Photoshop resource block (tag 34377) for IPTC, the
vanishing-point planes and HDR previews, but it drops the Work Path (1025),
saved paths (2000-2997) and the clipping designation (2999). A saved TIFF
therefore carries neither its paths nor its clipping path.

`docs/02-ui-ux/panels/paths-panel.md` requires TIFF for a non-PostScript
clipping workflow (parity criterion 7). Issue #1761.

## What Changes

- **TIFF saves carry the paths.** Tag 34377 includes the document's current Work
  Path, saved paths and clipping designation, encoded by
  `pictura_codec::path_resources` with the same records and fixed-point
  coordinates as PSD. Unchanged path resources keep their stored bytes; a
  document with no paths writes no path resources.
- **TIFF opens restore the paths.** A TIFF's Photoshop block is resolved into
  the document's Work Path, saved paths and clipping designation, as a PSD read
  does.
- **Other output is unchanged.** JPEG, PNG and WebP keep their current metadata
  policy; only TIFF gains the path resources.

## Capabilities

- ADDED `codec/tiff-path-resources`: the path and clipping resources in TIFF
  tag 34377, written on save and read on open.

## Impact

`crates/pictura-codec/src/{path_resources.rs,raster_metadata/mod.rs,lib.rs}`,
`crates/pictura-app/src/cxxqt_object/open_jobs/imp.rs`, codec unit and save
oracle tests, `PARITY.md`, `ROADMAP.md` and the parity-gap register.
