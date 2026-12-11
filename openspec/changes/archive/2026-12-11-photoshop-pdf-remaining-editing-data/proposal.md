# Proposal

## Why

Since #1782 and #1787, a Photoshop PDF saved with Preserve Photoshop Editing
Capabilities carries Photoshop's own `/PieceInfo /AdobePhotoshop` editing data
for Gray, RGB, CMYK, and Lab documents at 8 or 16 bits. Some document features
still travel only in Pictura's `/Pictura` payload, so Photoshop drops them on
reopen (#1812, parity row P-FMT-10):

- the `photoshop:` XMP properties Photoshop writes beside its editing data;
- alpha and spot channels;
- Indexed, Duotone, Bitmap, and Multichannel documents.

## What Changes

- Whenever the `/AdobePhotoshop` data is written, the document's XMP packet
  also carries the `photoshop:` properties found in Photoshop-saved references:
  - `ColorMode`, the PSD colour-mode number;
  - `ICCProfile`, the embedded profile's description;
  - `TextLayers`, one `LayerName` / `LayerText` entry per type layer, bottom
    first.
- Bitmap, Indexed, and Duotone documents carry the `/AdobePhotoshop` data in
  the layout Photoshop writes for each. That layout has no layer blocks for
  Bitmap and Indexed, a Group 4 Bitmap composite, an `/Indexed` palette, and a
  `DeviceN` Duotone with its options as image resource 1018. The Duotone
  preview lookup is approximate.
- The alpha and spot channels of 8-bit documents travel in Photoshop's `Alph`
  block and `/SpotChannels` images.
- Every Photoshop editing-data block list ends with `FMsk`, as every
  reference does.
- The reader rebuilds all of the above, so Photoshop-saved PDFs of these kinds
  open in Pictura with their modes and channels.
- These stay in `/Pictura` only, recorded in the trackers:
  - Multichannel, for which Photoshop itself offers no Photoshop PDF;
  - the extra channels of 16-bit documents, for which there is no reference.
- The layouts come from owner-made Photoshop CC 2015 references: one PDF per
  case, plus PSD twins of the Duotone and channel documents. They are read
  through `PICTURA_PDF_CORPUS` and never committed.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interop/pdf-export`: Preserve Photoshop Editing Capabilities narrows its
  ceiling; new requirements cover Photoshop's XMP layer properties, the
  Bitmap, Indexed, and Duotone layouts, and alpha and spot channels.

## Impact

- `crates/pictura-codec/src/pdf/`: `xmp.rs`, `photoshop.rs`, `read.rs`,
  `mod.rs`, a T.6 decoder in `ccitt.rs`, and new `photoshop_modes.rs` and
  `photoshop_channels.rs`; tests in `pdf/tests/photoshop*.rs`.
- `PARITY.md` P-FMT-10, `ROADMAP.md`, and `docs/dev/doc-code-parity-gaps.md`
  WF-2.
- No new dependency.
