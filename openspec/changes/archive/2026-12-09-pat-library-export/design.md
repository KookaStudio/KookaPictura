# Design

## Import

`pictura_codec::patterns::parse_named_pattern` keeps returning `PatternPixels`
(RGBA8), so the rest of the renderer is unchanged. The decoder resolves the
colour-plane count from the record's image mode before reading channels:

| Mode | Code | Colour planes | RGBA8 rendering |
|---|---|---|---|
| Bitmap | 0 | 1 | set bit is black, clear bit is white |
| Grayscale | 1 | 1 | replicate the plane |
| Indexed | 2 | 1 | resolve through the 256-entry interleaved palette, apply the transparent index when no alpha plane exists |
| RGB | 3 | 3 | direct |
| CMYK | 4 | 4 | existing profile-free `cmyk_to_rgb` |
| Multichannel | 7 | 1 | first plane as grayscale |
| Duotone | 8 | 1 | first plane as grayscale |
| Lab | 9 | 3 | existing `lab_to_rgb` |

Channel samples are normalized to bytes before the mode conversion:

- 1-bit: MSB-first bits, expanded to 0/255.
- 8-bit: unchanged.
- 16-bit: big-endian unsigned, Photoshop's 0–32768 range, scaled to 0–255.
- 32-bit: big-endian IEEE float, clamped to 0–1, scaled to 0–255.

Raw (0) and PackBits (1) channels are decoded at every depth; the existing
8-bit path keeps ZIP support. The channel rectangle must still match the
pattern rectangle, and the existing pixel cap and slot-count bounds stay.

An Indexed record carries a 768-byte interleaved RGB palette after the Pascal
identifier, normally followed by two `u16` values (meaningful colour count and
transparent index). The decoder treats a following `u32` of 3 as the
Virtual Memory Array version and therefore as the no-palette/no-footer form, so
embedded records that omit the palette still parse.

The `phry` tagged hierarchy after the records is not interpreted; the existing
"PAT trailer was not imported" diagnostic remains.

## Export

`preset_library::encode_pat` writes `8BPT` version 1, a `u32` record count, and
one unframed record per entry:

- A tile whose RGB channels all agree becomes a Grayscale record (mode 1, one
  colour plane); every other tile becomes RGB (mode 3, three colour planes).
- The Virtual Memory Array declares 24 colour slots, matching Photoshop. The
  mode's planes occupy the leading slots, the remaining slots are unwritten,
  and the last of the two alpha slots is written when any pixel is not opaque.
- Channels are 8-bit raw planes. Names and identifiers are preserved; the
  writer refuses an entry that is not a Pattern payload, an empty or
  inconsistent raster, an identifier over 255 bytes, or a tile over the
  existing byte budget.

`preset_encode_set` resolves `Payload::BuiltIn(index)` for a Patterns export
through `pictura_render::builtin_pattern` before calling the codec writer, so
the default Patterns list is exportable.

## Non-goals

- Preserving the source color mode or bit depth after import; the app model is
  RGBA8, so the conversion is one-way.
- Writing CMYK, Lab, Indexed or high-precision records. The writer emits RGB
  and Grayscale only.
- Parsing or writing the `phry` group hierarchy.
