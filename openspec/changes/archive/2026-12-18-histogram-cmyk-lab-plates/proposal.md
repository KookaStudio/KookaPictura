# Proposal

## Why

The Histogram panel's Channel menu follows the working RGB model rather than
the document mode. A CMYK or Lab document converted for editing therefore lists
RGB, Red, Green, Blue, Luminosity, and Colors instead of its source-mode plates.
Issue #1891 (parity gap PAN-7) closes the remaining channel-menu gap from #515
against `docs/02-ui-ux/panels/histogram-panel.md` (PAN-015) and
`docs/07-color-painting/histogram-and-info.md` (CLR-004).

## What Changes

- **Mode-aware Channel menu.** A CMYK document offers Composite, Cyan, Magenta,
  Yellow, Black, Luminosity, and Colors; a Lab document offers Lightness, a, and
  b. All Channels View stacks the four CMYK plates or three Lab plates.
- **Source-mode binning.** For a converted CMYK or Lab document the histogram
  bridge bins the document's source-mode plates (retained source planes when
  they still match the working composite, otherwise the working RGB encoded into
  the source mode). RGB working planes remain the fallback for RGB and
  grayscale documents.
- **Out of scope.** The adjustment-preview overlay remains #1890.

## Capabilities

### Modified Capabilities

- `ui/histogram-panel`: the Channel menu and bins follow the document's color
  mode for converted CMYK and Lab documents.

## Impact

- Rust: `cxxqt_object/image_adjust/histogram/` reads and encodes CMYK/Lab source
  plates, widens the bin layout per mode, and keeps the existing RGB protocol.
- C++: `panels/histogram_panel.{h,cpp}` builds the mode-specific Channel menu,
  composites and colorizes the CMYK/Lab plates, and sizes All Channels plots.
- Trackers: PARITY P-PAN-08, ROADMAP #1891, and parity gap PAN-7.
