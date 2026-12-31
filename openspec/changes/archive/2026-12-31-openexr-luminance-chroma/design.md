# Design

## Context

The `exr` crate rejects a subsampled channel while it validates the header, and
sizes every block as if all channels had full resolution. Its codecs are public
through `Compression::decompress_image_section_from_le`, and most of them
already read `ChannelDescription::sampling`.

## Goals / Non-Goals

**Goals**

- Open what OpenEXR's `RgbaOutputFile` writes with `WRITE_YC` and `WRITE_YCA`,
  with the colours its reader gives.
- Leave files without subsampling on the path they use now.

**Non-Goals**

- Writing luminance/chroma files. Save writes `R`, `G`, `B`.
- Subsampled `R`, `G`, `B` or `A`, and factors other than 2x2.
- Odd data windows. OpenEXR requires the window's origin and size to be
  multiples of the sampling factor and its library refuses to read or write
  anything else. Odd display windows and odd chroma planes are valid and open.

## Decisions

### Getting past the crate's header check

The sampling factors are read from the header bytes, and the crate parses the
file through a reader that returns 1 in their place. The file is not copied, so
one that is refused as over budget costs no extra memory. The factors are put back on the parsed header of the opened part, after the
data window is checked against them. A fork or a patched dependency would do the
same for more upkeep.

### Decompressing a subsampled block

A row holds a channel only when its number is a multiple of the channel's
factor, so a block's byte count is summed over its rows.

| Compression | How |
|---|---|
| None, or a block stored raw | used as is |
| RLE, ZIPS, ZIP | the codec sees bytes only; the block is one row of half samples with the same byte count |
| PIZ, PXR24, DWAA, DWAB | the crate's codec with the real factors, and bytes per pixel set to the true average |
| B44, B44A | one channel at a time, padded to whole 4x4 cells; the crate multiplies a subsampled channel's size by its factors |

The average is a whole number unless exactly one of `RY` and `BY` is a half
channel, the other being absent or 32-bit. Those files are refused in these four
compressions, because the crate has no way to take a fractional size; no writer
is known to make them. They open in every other compression.

### Reconstructing the colours

The steps are those of OpenEXR's `RgbaInputFile` (`ImfRgbaYca.cpp`,
BSD-3-Clause), in 32-bit instead of half float:

1. Fill in the missing chroma columns, then rows, with its symmetric 14-tap
   filter. Past an edge the last stored sample repeats.
2. `R = (RY + 1) Y`, `B = (BY + 1) Y`, and `G` from the luminance weights. Zero
   chroma gives exactly `Y` in all three.
3. Reduce the saturation of a pixel that is far more saturated than its
   diagonal neighbours, which removes the fringes the filter leaves at edges.

Full-resolution chroma needs step 2 only. The weights are the `Y` row of the
RGB to XYZ matrix of the file's chromaticities. Unusable chromaticities fall
back to Rec. 709, as the document's profile does. Alpha is divided out after the
conversion, because the stored luminance is premultiplied.

A missing `RY` or `BY` reads as 0, like a missing colour channel.

### Checking

ImageMagick writes the fixtures through the OpenEXR library. It reads such files
wrong (7.1.1-47 leaves green uninitialised), so the reference decodes come from
the library's own `ImfInputReadPixels`. They are committed as RGB files, and the
comparison runs without either installed.

## Risks / Trade-offs

- **Memory.** The conversion holds 8 more bytes a pixel; the budget charges it.
- **File > Save** rewrites the file as RGB, which is larger. Nothing is lost.
