# Design: DBP for GX680, S5000 and S5500 colour (#1742)

## DBP for GX680

LibRaw 0.22.1 handles raw width 5504 without a RAF-data (`0xC000`) record
in `identify.cpp`: `unpacked_load_raw_FujiDBP` reads eight tiles of
`raw_width / 8` columns by the full height, one after another; the margins
are 8 rows and 32 columns; `flip = 6`. Its layout record `00 01 02 01`
makes it a SuperCCD lattice, so the generic `fuji_width` step follows:
`fw = 5440 >> 1 = 2720`, a 6560 × 6559 grid. The reader instead took the
`0x0121` size (2720 × 7680), which names the turned image: `fw` and the
height came out swapped, and the tiles were read as rows.

With the tiles undone (`raf_superccd::untile_dbp`) the plane equals rawpy's
`raw_image` word for word, and with LibRaw's area the grid equals LibRaw's
and the render correlates at 0.99989. The width rule comes before the inset,
as in LibRaw.

## Word-section CFA

LibRaw never reads the colours of record `0x0130`; a word-section file
keeps the default `filters = 0x94949494` (RGGB) unless a width case sets
another. The two upright word-section bodies in the corpus are the S200EXR
(layout and default agree) and the S5500 (layout BGGR). Each 2 × 2
position's share of its block, correlated with the camera JPEG's
chromaticity, puts red at (0, 0) and blue at (1, 1) of the S5500's plane:
RGGB. Its old row (1.75 ΔE) had absorbed the swap, with entries near ±9;
the refit is ordinary and gains its tungsten matrix.

## S6000fd and S6500fd

In `identify_finetune_dcr`, a file without `0xC000` whose width has no case
of its own takes its directory's inset unless its model (`FinePix` and a
space stripped) starts with `S6000` or `S6500`. Those two keep the `0x0121`
area centred in the plane: 4096 × 1544 from column 64, `fw` 2048, a
3592 × 3591 grid. The reader took the inset (4048 × 1518), a grid 50 cells
smaller. `active_area` now takes the model and applies LibRaw's rule.

## White-balance correction

`parse_fuji` scales red and blue of every white-balance record it reads
(`get_average_WB`: as-shot `0x2FF0` and presets `0x2000`–`0x2410`) for
models matching `S2Pro`, `S20Pro`, `F700`, `S5000`, `S7000` (red
10 / 17 / 0.652941, blue (2 / 3) / (3 / 4 + 1 / 300)) and `DBP`, `DX-2000`
(0.7632653061, 0.8591549296), truncating to integers. rawpy's
`camera_whitebalance` confirms it on the corpus (DBP red 258 → 196, blue
179 → 153). The reader corrects the as-shot neutral and the fitter the
presets, both matched on the model name as LibRaw matches it.

## Fits

| Body | Before | After |
|---|---|---|
| DBP for GX680 | 4.7, rejected | 1.24 |
| FinePix S5000 (raw.pixls.us) | 4.25, rejected | 3.1 |
| FinePix S5000 (rawsamples.ch) | 6.38, rejected | 1.5 |
| FinePix S5500 | 1.75 | 1.53, paired |
| FinePix F700 | 3.37 | 1.99 |
| FinePix S7000 | 2.4 | 1.13, paired |
| FinePix S2 Pro (rawsamples.ch) | 2.29 | 1.37 |
| FinePix S6000fd | 5.42, rejected | 3.12, paired |
| FinePix S6500fd | 3.06 | 1.28, paired |

Every other fit reproduces byte for byte. The generator keeps its rule
(first sample with both matrices), so the S5000 takes the raw.pixls.us
sample and the S6000fd / S6500fd row the S6000fd sample; ranking by error would move eighteen other bodies.

## Samples

No new file was found for the S100FS, S5000 or DBP. The DBP's 2018 ColorChecker
shots (weldpass.com) are gone, and the domain is parked. A second raw.pixls.us DBP
upload (id 2069) returns nothing. DPReview's S100FS and S5000 reviews offer no
RAF downloads. Imaging Resource lists S100FS RAFs (`YDSCF1919.RAF`,
`YDSCF1921.RAF`, ISO 3200) and lab shots, but refuses scripted downloads;
the files the owner supplied by hand were an X-T3 and the already-fitted
X-T2 sample, so the S100FS stays without colour.
