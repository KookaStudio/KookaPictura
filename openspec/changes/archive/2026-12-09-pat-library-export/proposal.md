# Proposal

## Why

`#1655` shipped Define Pattern and scripted fills, but the Preset Manager can
only import `.pat` libraries: Patterns have no Adobe export, and the importer
understands only 8-bit RGB and Grayscale records. Photoshop pattern libraries
in the other documented modes and precisions therefore lose tiles on import,
and users cannot share a Pictura pattern library with Photoshop (`#1790`).

## What Changes

- Decode standalone and embedded `.pat` records in every documented color mode
  (Bitmap, Grayscale, Indexed, RGB, CMYK, Multichannel, Duotone, Lab) and at
  1/8/16/32-bit, normalizing samples to the existing RGBA8 tile model. Indexed
  palettes and the standalone transparent-palette footer are honored.
- Write standalone Adobe `.pat` (`8BPT` version 1) libraries from pattern
  entries using Photoshop's 24-colour-slot plus two-alpha Virtual Memory Array
  layout. RGB tiles stay RGB; tiles whose colour planes agree are written as
  true Grayscale records. Alpha is preserved.
- Offer the `.pat` writer in Preset Manager Save Set for the Patterns page and
  resolve built-in pattern entries to their tiles before export.
- Leave the `phry` group hierarchy and source-mode round-tripping out of scope:
  imported modes are normalized to RGBA8, and a trailing hierarchy block is
  reported as a diagnostic.

## Capabilities

### New Capabilities

### Modified Capabilities

- `codec/preset-libraries`: broader `.pat` import coverage and Adobe `.pat`
  export.
- `ui/preset-manager`: Patterns Save Set offers an Adobe `.pat` export.

## Impact

`pictura-codec` pattern decoding and preset library writer, `pictura-app` preset
set encoding and the Preset Manager file filters, Rust tests, a Qt Test, and the
`ROADMAP.md`/`PARITY.md` trackers. No new dependency.
