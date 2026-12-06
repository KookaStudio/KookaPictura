# Design: Fujifilm RAF Provia gaps (#1739)

## HS10 reader

The HS10's raw directory records 3664 × 2742 12-bit photosites, packed most
significant bit first (`0xF006` = 1) in rows of 1374 32-bit words (5496
bytes), but `0xF008` counts 15 073 280 bytes: 3248 more than the rows hold.
The reader required `stride × height == stored` exactly. It now accepts
`stride × height ≤ stored < stride × (height + 1)`. A whole row or more past
the rows is still refused as another layout. Decoded this way, the plane
equals LibRaw 0.22.1's raw plane sample for sample (checked through rawpy).

The HS10 shares its layout record `0A 0B 09 08` with the X-A2, X-A3, XF10
and HS30EXR, which LibRaw and the reader both read as RGGB. LibRaw's
`identify.cpp` sets `filters = 0x16161616` (BGGR) for raw width 3664 in
files without a RAF-data (`0xC000`) record, and the HS10 is that width. With
RGGB the HS10's fit missed the camera JPEG (median 5.06 ΔE). With BGGR it
fits at 1.96, which confirms LibRaw's reading. The rule is keyed as LibRaw
keys it, by width and the missing record, not by model name.

LibRaw's other BGGR overrides in that branch, the 3328-wide F900EXR and
HS50EXR and the DBP for GX680, already decode with LibRaw's pattern, so
nothing changes for them.

## Samples

| Body | Source | Film / saturation | Result |
|---|---|---|---|
| FinePix HS10 | raw.pixls.us (already linked) | standard | fits after the reader fix |
| X20 | rawsamples.ch `RAW_FUJI_X20.RAF` | Provia, normal | fits |
| FinePix S2 Pro | rawsamples.ch `RAW_FUJI_S2PRO.RAF` | untagged | fits |
| FinePix S5000 | rawsamples.ch `RAW_FUJI_S5000.RAF` | untagged | misses the gate |
| X-T2 | raw-files.com (Dropbox), four files | Provia, normal | two fit, two too grey |

Photo Insomnia's X-T2 launch files are all Velvia. Photography Blog and
Imaging Resource refuse scripted downloads, so they were not used.
