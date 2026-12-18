# Design

## Source

Ported openly from LibRaw 0.22.1 (tag `0.22.1`, commit
b860248a89d9082b8e0a1e202e516f46af9adb29): `ljpeg_start` / `ljpeg_row`
(sRAW branch) and `canon_sraw_load_raw` in `src/decoders/decoders_dcraw.cpp`,
the `sRAW_WB` ColorData reader in `src/metadata/canon.cpp`, and the sRAW size
rules in `src/metadata/identify.cpp` and `src/utils/open.cpp`. LGPL-2.1 taken,
distributed under GPL-3.0-or-later; the new file carries LibRaw's copyright
notice.

## Decoder

`ljpeg` gains `header()` (precision, frame size, component count, first
component's sampling) and `decode_subsampled(data, rows, row)`. A unit (MCU)
holds `h·v` luma samples then one Cb and one Cr; a frame row holds
`width / h` units and the frame `height / v` rows, decoded up to `rows`.
Prediction follows LibRaw: every luma sample but the row's first takes the
previous luma sample (across units), the predictor then combining it with the
row above when not on the first row or column; chroma predicts like a normal
component. `frame()` and `decode()` keep refusing subsampled frames, so the CFA
readers are unchanged.

## Reader (`cr2_sraw.rs`)

1. Raw IFD at byte 12, compression 6, strip, slices `0xC640`.
2. Size: `(W, H)` = frame width and height, swapped when `H > W`; 7200 × 3888
   becomes 6480 × 4320 (EOS 5DS). When `H / W` is outside 0.57–0.75 and the
   sensor information has a sensor size, the plane is that size and the crop
   is the sensor information's active area; 4032 × 3402 on an EOS 80D is a
   4536 × 3024 plane cropped at left 28, top 8. Otherwise visible widths 3344
   and 3872 become 3272 and 3866 (the fill drops columns past them).
3. Fill: per slice (`[n, w, last]`: `w·2/units` columns per slice), per row
   step `v`, per column pair: the next unit; its `h·v` luma samples go to
   `(col + i%2, row + i/2)`, chroma `− 16384` to `(col, row)`.
4. Chroma interpolation: odd rows (mRAW) average the rows above and below,
   then odd columns average left and right, rounding `(a + b + 1) >> 1`, edges
   copied.
5. YCbCr → RGB. Model ID (maker note `0x0010`) 5D Mark II, 7D, 50D,
   1D Mark IV or 60D: chroma `×4 + hue` (i16 wrap), then the 50/22929,
   −5640/−11751, 29040/−101 `>> 14` formula; hue `(sraw + 1) << 2`, or
   `sraw << 1` for model IDs ≥ 1D Mark IV and the 5D Mark II after firmware
   1.0.6 (maker note `0x0007`). Other bodies: `Y − 512` below the 5D Mark II,
   then `R = Y + Cr`, `B = Y + Cb`, `G = Y + ((−778·Cb − 2048·Cr) >> 12)`.
6. Scale `(v · sraw_mul[c]) >> 10`, clip 0–32767. `sraw_mul` is ColorData's
   RGGB quadruple at word 0x4e, 0x62, 0x7b or 0x80 by ColorData length (as
   LibRaw), each scaled by `max / 1024` in f32; without it the file is refused
   (LibRaw would decode black).
7. Normalize by 16383 (LibRaw's maximum) to 0–65535, crop.

Colour, make, model, orientation: as full-size CR2 (`camera_color` with the
maker note's as-shot neutral). The result is a `LinearDng`.

## Routing

`is_linear_raw` / `read_linear_raw` in `develop.rs` cover a linear DNG and a
CR2 sRAW; `decode_raw_source` and the app's DNG save use them.

## Verification

Development: the port is compared sample for sample with LibRaw 0.22.1's
`raw_image_visible` (rawpy) on 33 sRAW/mRAW files from 16 bodies (raw.pixls.us and
the owner's EOS 7D, not committed). Committed: synthetic sRAW CR2s (unit layout, interpolation,
both formulas, geometry, refusals) and an opt-in corpus test scoring the
as-shot develop against each file's embedded JPEG.
