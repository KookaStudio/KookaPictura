# Design

## Context

`pdf::read::photoshop_psd` (#627) rebuilds a PSD from the editing data
Photoshop writes. Three Photoshop-saved PDFs, read in this change, confirm that
layout:

- CC 2015, PDF 1.4: `pdf_from_fotoshop.pdf` and `pdf_test3_fromPS.pdf`.
- PDF 1.7, encrypted: `pdf_from_fotoshop2.pdf`.

The page's `/PieceInfo /AdobePhotoshop` holds `/LastModified` and `/Private`,
and `/Private` is:

```
<< /CompositeImage n R  /EmbedFonts true  /ExportCrispy true
   /ImageResources n R  /RoundTrip true  /SaveTransparency true
   /StandardImageFileData n R  /StandardImageFileLength <inflated bytes>
   /UseTextOutlines false >>
```

- `CompositeImage` is an image XObject: `/Name /X`, `/FlateDecode`, and
  `/DecodeParms << /Predictor 2 /Colors c /BitsPerComponent b /Columns w >>`.
  Its colour space is a device space, or `ICCBased` when the document carries a
  profile.
- `ImageResources` is the PSD image-resources section, deflated.
- `StandardImageFileData` is deflated `8BIM` blocks: `Layr`, `LMsk`, `Patt`,
  `Txt2`, `FMsk` in the samples, each padded to 4 bytes.

## Decisions

### D1. Both payloads, Pictura's read first

By owner decision, the `/Pictura` PSD stays beside the Adobe data. `editing_psd`
already prefers `/Pictura`, so reopening in Pictura does not change and keeps
what Adobe's layout cannot carry. This costs a larger file.

### D2. Split one PSD serialization

`photoshop.rs` takes the payload bytes `editing_payload` already produces and
splits them, the exact inverse of the reader:

- the resources section goes to `ImageResources`;
- the layer-info body becomes `Layr` and the global mask becomes `LMsk`;
- each additional-information block is copied as is (`8BIM` / `8B64` key) and
  re-padded to 4 bytes;
- the image-data section is decoded from Raw or RLE into the interleaved
  composite.

One serialization means the two payloads cannot drift, and the PSD writer stays
the single place that knows the layer records. The composite comes from the
PSD, not from the page raster: the page may be converted to a destination or
proof space, while Photoshop reconstructs the header from the composite's
space and depth. `Layr` and `LMsk` are always written, as every Photoshop sample has them. An
empty `LMsk` gets Photoshop's default mask, and resources without a
ResolutionInfo get one at the page resolution, in this copy only: Photoshop
CC 2015 refused editing data with either empty. The layer data and the
composite are written to their Flate streams a piece or a row at a time from
the borrowed PSD, so the Adobe copy adds no buffer the size of the layers or
the composite.

### D3. Supported subset

Adobe data is written for Gray, RGB, CMYK, and Lab at 8 or 16 bits, the modes
whose header the composite space can state and the reader rebuilds. The other
modes are left out:

- Indexed and Duotone need the colour-mode-data section, which has no stream
  in the layout.
- Bitmap and Multichannel need spaces the layout was never observed with.

For those modes only `/Pictura` is written. `CompositeImage` carries the colour
channels only. Alpha and spot channels stay in `/Pictura`, because no reference
shows where Photoshop puts them in a PDF.

### D4. Sample values

PDF CMYK is ink amount, and PSD stores it ink-inverted, so the writer inverts
CMYK. 16-bit samples are big-endian in both formats. Predictor 2 applies per
sample at 8 and 16 bits, as the reader's `undo_tiff_predictor` already undoes.

### D5. Flags mirror the samples

The flags are copied from the samples: `RoundTrip`, `EmbedFonts`,
`SaveTransparency` and `ExportCrispy` true, `UseTextOutlines` false. Their
effect is Adobe's and unpublished. Photoshop wrote these values for a type
document, which is the closest observed case. `StandardImageFileLength` is the
inflated length.

### D6. Encryption and linearization

The new objects are ordinary page-owned objects, so the existing encryptor and
the Fast Web View page-object ordering cover them without new code.

## Risks / ceiling

- No CI test can open the file in Photoshop. The owner checks it by hand
  (open, layers present, type editable, resave). P-FMT-10 moves to `Y` only
  after that confirmation.
- Not written: alpha and spot channels, the Indexed, Duotone, Bitmap, and
  Multichannel modes, Photoshop's XMP `photoshop:` layer properties, and
  Photoshop's glyph-clip page text (owner kept Pictura's live text).
