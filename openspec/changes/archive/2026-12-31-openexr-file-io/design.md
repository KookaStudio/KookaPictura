# Design

## Context

Pictura's 32-bit documents hold `Samples::F32` planes with straight alpha, in
RGB or Grayscale. Their stored composite and layer channels are an 8-bit
narrowing. The canvas shows them through the HDR preview, which reads the float
scene. AVIF and JPEG 2000 are the routing precedent: detected by signature
before the probe, decoded by the engine, saved through a `SaveKind`.

## Goals / Non-Goals

**Goals**

- Open the main image of an OpenEXR file at full precision.
- Save 32-bit RGB and Grayscale documents, with alpha, readable elsewhere.
- Refuse what is unsupported with a message that says why.

**Non-Goals**

- Importing parts or layers as Pictura layers, and writing multi-part files.
- Subsampled channels (luminance/chroma `Y`/`RY`/`BY`) and deep data. The `exr`
  crate rejects both while it reads the header.
- Tiled output, custom attributes, and Export As.
- Any claim about how CS6 itself treats these files. No oracle is available.

## Decisions

### Channel layouts

| File | Document |
|---|---|
| `R`, `G`, `B` (any subset; a missing one reads as 0) | RGB, 32-bit |
| the same with `A` | RGB, 32-bit, with transparency |
| `Y` | Grayscale, 32-bit |
| `Y`, `A` | Grayscale, 32-bit, with transparency |
| `name.R`, `name.G`, `name.B` (optional `name.A`), or `name.Y` | as above, only when no part has an unprefixed image |

Half and float samples become the same number in 32-bit float. A uint sample
becomes its numeric value. The first part with an unprefixed image wins;
otherwise the first prefixed one, by channel order. Other parts and channels
are listed in a notice after opening.

### Colour

- Samples are not converted. The document's working profile is a linear RGB
  profile with the file's chromaticities, or Rec. 709 when the file has none or
  has unusable ones. Luminance files get a linear Gray profile.
- The Color Settings incoming-profile policy is not applied. The policy chooses
  what to do with an embedded profile; linear light is part of the format, and
  dropping the tag would show the image wrongly.
- On save, a document whose profile is linear is written as is. Any other
  matrix/TRC profile is linearised through its curves. A table curve is
  extended above 1 with its estimated gamma, and negatives are mirrored. An
  untagged RGB document counts as sRGB; an untagged Grayscale one uses the
  working Gray, or Gray Gamma 2.2. A profile without a matrix is converted to
  linear Rec. 709 by lcms2.
- RGB files always carry `chromaticities`, derived from the profile's colorants
  with its chromatic adaptation undone, and rounded to four decimals.

### Alpha

OpenEXR colour is premultiplied and Pictura's is straight. Opening divides by
alpha where it is above 0 and below 1; saving multiplies. Alpha is clamped to
0–1. Where alpha is 0 the stored colour is kept in the layer but is invisible,
so purely additive pixels are lost on a round trip. An all-opaque image opens
as a locked Background with no alpha, and an opaque document writes no `A`.

### Windows

The canvas is the display window. The layer is the data window at its offset,
pixels outside the canvas included. Without alpha, a data window that differs
from the display window gives a layer that is opaque inside it. Saving writes
the canvas as both windows. Pixel aspect ratio is carried both ways.

### Non-finite samples

The engine assumes finite samples, so NaN opens as 0 and infinities as ±65504,
the half-float maximum. Half output clamps to the same range.

### Reading safely

- Dimensions, plane totals and the largest block of every part are checked
  against `ImageBudget` before any chunk is read.
- Every block of the image must be present exactly once.
- The crate runs inside `catch_unwind`; a panic is reported as a damaged file.
- A DWA block stores its own section sizes and the crate allocates from them. An
  allocation that fails aborts the process, which `catch_unwind` cannot stop, so
  the reader refuses sizes beyond what the block's pixels can hold first.
- Chunks are decompressed in batches on the codec's rayon pool.

### Writing

- `encode` takes the flattened straight-alpha float pixels from the caller. The
  8-bit composite the other writers use would lose the range, and
  `doc.source.planes()` is stale after an edit. `save_document` uses the stored
  planes, for callers without a renderer.
- Scanline, increasing line order, one part. No custom attributes, because the
  crate keeps those in a `HashMap`, whose order is not deterministic.
- Default options: float, ZIP. Float loses nothing. ZIP is lossless and is read
  everywhere.
- 8-bit and 16-bit documents, and other modes, are refused with a message to
  convert to 32 Bits/Channel. Converting silently would label display-referred
  data as scene-linear.

### Display

`hdr_display_region` rounded to 8 bits and then converted the profile. In a
linear profile the first 8-bit step is sRGB 13, so shadows band. A document
with a working profile now converts in float and rounds once, at the end.

ponytail: views that read the stored 8-bit composite (panel thumbnails) still
convert from 8-bit linear.

### Routing

`SaveKind::Exr` has wire code 17 and `SaveFormat::Exr` catalog id 20. The
module is named `openexr` so it does not shadow the `exr` crate.

## Risks / Trade-offs

- **Two of the twelve sample files checked are luminance/chroma** and stay
  refused. Supporting them needs decompressors that know subsampling.
- **Memory.** Opening holds 32-bit canvas and layer planes; saving holds 16
  bytes a pixel. The save gate charges it.
