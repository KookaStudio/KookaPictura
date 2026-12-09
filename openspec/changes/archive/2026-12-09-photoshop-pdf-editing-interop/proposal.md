# Proposal

## Why

With Preserve Photoshop Editing Capabilities on, the Photoshop PDF writer
embeds Pictura's own PSD under `/PieceInfo /Pictura`. Photoshop does not read
that dictionary, so a Pictura PDF reopens in Photoshop flattened, and parity row
P-FMT-10 stays Partial (#1513). Pictura already reads the layout Photoshop
itself writes (`/PieceInfo /AdobePhotoshop`, #627). The writer can therefore
emit the same layout, and its output can be checked against Photoshop-saved
reference files.

## What Changes

- With Preserve Editing on, the page carries a second private dictionary,
  `/PieceInfo /AdobePhotoshop`, laid out as Photoshop writes it. It holds:
  - `/ImageResources`, the PSD image-resources section;
  - `/StandardImageFileData`, the layer data as `8BIM` tagged blocks: `Layr`,
    `LMsk`, then the additional layer information, each padded to 4 bytes;
  - `/StandardImageFileLength`;
  - `/CompositeImage`, the flattened image with TIFF predictor 2;
  - Photoshop's round-trip flags.
- The `/Pictura` payload stays, by owner decision. Pictura keeps reopening from
  it first, so extra channels and the modes Adobe's layout cannot carry still
  round-trip.
- The Adobe data is split from the same PSD serialization the `/Pictura`
  payload embeds, so both always describe the same document.
- Gray, RGB, CMYK, and Lab documents at 8 or 16 bits carry the Adobe data.
  Indexed, Bitmap, Duotone, and Multichannel documents carry only the `/Pictura`
  payload. Alpha and spot channels are kept only in the `/Pictura` payload.
- Corpus tests compare the written layout with Photoshop-saved PDFs, which are
  never committed and are read through `PICTURA_PDF_CORPUS`. The tests also
  rebuild those references with the reader. The owner confirms the result in
  Photoshop as a manual reviewer step.
- The page's live text does not change (owner decision): it stays solid-fill
  text in its embedded font, not Photoshop's glyph clip over a page image.

## Capabilities

### Modified Capabilities

- `interop/pdf-export`: Preserve Photoshop Editing Capabilities also writes
  Photoshop's own editing-data layout, and stops disclaiming Photoshop reopening
  for the supported subset.

## Impact

- `crates/pictura-codec/src/pdf/` gets a new `photoshop.rs`, the inverse of
  `read::photoshop_psd`, plus wiring in `mod.rs`.
- Tests are added in `pictura-codec` (unit, psd-tools oracle, corpus).
- `PARITY.md` P-FMT-10, `ROADMAP.md`, and the docs↔code parity-gap row WF-2
  record the scope and the ceiling.
- No new dependency.
