# Design: vendor-raw-canon-cr2-colour-18mp

The fit method, acceptance limits (60 blocks, a*b* spread 6, median 4 ΔE),
preset placement and the generator's choice among a body's samples are
#1574's, #1579's and #1583's, unchanged.

## Samples and fits

Samples are from raw.pixls.us (one directory per body, the copies #1476
scored its phase on) and, for the 7D and 1100D, from the owner. Two of the
owner's 1100D files were byte copies of the raw.pixls.us ones and are not
listed again. They are fit inputs only and are not committed;
`camera-jpeg-fits.json` records each file's name and SHA-256.

| Body | Sample | Version | Blocks | Median / p90 ΔE | Spread | Verdict |
|---|---|---|---|---|---|---|
| EOS 550D | EOS_550D__IMG_4047.CR2 | 7 | 487 | 2.81 / 7.32 | 25.6 | passes; rejected on review (600D proxy) |
| EOS 60D | EOS_60D__IMG_2014.CR2 | 9 | 508 | 1.26 / 2.43 | 7.0 | passes; rejected on review (600D proxy) |
| EOS 1200D | EOS_1200D__IMG_0008.CR2 | 10 | 316 | 0.62 / 1.40 | 3.1 | rejected (too grey) |
| EOS Rebel T5 (1200D) | EOS_Rebel_T5__IMG_0764.CR2 | 10 | 254 | 1.04 / 2.42 | 12.4 | passes; rejected on review (600D proxy) |
| EOS 1100D | EOS_1100D__IMG_0962.CR2 | 9 | 516 | 0.27 / 0.52 | 4.5 | rejected (too grey) |
| EOS Rebel T3 (1100D) | EOS_Rebel_T3__IMG_0294.CR2 | 9 | 321 | 1.13 / 2.48 | 7.3 | passes; rejected on review (ill-conditioned) |
| EOS 1100D | RAW_CANON_EOS_1100D.CR2 (owner) | 9 | 247 | 4.27 / 9.25 | 17.3 | rejected (median over 4; ISO 3200 indoors) |
| EOS 7D | owner sRAW1 / sRAW2 | — | — | — | — | not fittable: sRAW holds no mosaic |

## The 18 MP bodies take the 600D's matrices

The 550D, 600D, 60D, 1200D and 7D share one 18 MP APS-C sensor, so one sound
matrix should reproduce every body's camera JPEG. The GUI walkthrough first
shipped each body's own JPEG fit and showed the 1200D (on the Rebel T5's
sunset fit) turning a blue sky slate-violet (hue 225° against the JPEG's
209°). Each candidate was then scored on every sample (median / p90
chromaticity ΔE, the fit's own measure, untrimmed):

| Matrix | 550D | 60D | Rebel T5 | 1200D |
|---|---|---|---|---|
| 600D spectral | 5.28 / 7.95 | 3.62 / 9.57 | 2.03 / 10.76 | 2.84 / 4.39 |
| 550D fit | 3.35 / 12.37 | 9.41 / 14.38 | 8.01 / 24.09 | 9.32 / 11.23 |
| 60D fit | 19.57 / 57.90 | 1.48 / 3.70 | 2.21 / 14.54 | 3.77 / 4.99 |
| Rebel T5 fit | 10.65 / 26.17 | 2.84 / 4.54 | 1.19 / 4.15 | 2.98 / 4.21 |

Each fit wins only on its own scene; the 600D's spectral matrices stay within
2 to 5 median everywhere. That is better than any fit carried to another
scene, not within the fit script's acceptance limit: the 550D's median (5.28)
is over the 4.0 limit, and the p90 reaches 10.76, so the rows stay marked
approximate. By owner decision all four bodies, with their regional
names, take the 600D's rows through `PROXIES`, which now writes one row per
source and basis. The three fits stay in `camera-jpeg-fits.json`, rejected on
review by SHA-256 with that reason, so a rerun reproduces the table.

## The EOS 7D

The owner's 7D samples are sRAW, so the first version of this change took
the 7D on the shared-sensor assumption alone. Review asked for a scored
full-size file and for the phase fix to be checked, since #1476 keys it on
the 5344 × 3516 plane. raw.pixls.us has two full-size 7D CR2s
(`RAW_CANON_EOS_7D-raw.CR2`, ISO 1250, a user-defined picture style;
`_MG_0001.CR2`, ISO 100, Landscape). Their plane is **5360 × 3516** with the
active area at left 168, top 56, so the #1476 rule did not apply, and the
600D matrices scored 92.2 and 82.4 ΔE median against the JPEGs: the wrong
phase. Scored with each candidate phase:

| Phase rule on 5360 × 3516 | RAW_CANON_EOS_7D-raw | _MG_0001 |
|---|---|---|
| none (before) | 92.20 / 98.85 | 82.39 / 133.50 |
| one row lower | **8.03 / 13.38** | **4.85 / 16.49** |
| one column over | 80.20 / 102.83 | 44.38 / 96.32 |
| both | 91.38 / 98.27 | 82.42 / 134.89 |

The 7D plane takes the same one-row shift, and the corpus test's preview
correlation and green agreement pass on both files (they failed before). The
first file's 8.03 reflects its user-defined picture style; the Landscape file
sits in the other bodies' range. As-shot temperatures are 5165 K and 6490 K
against the camera's recorded 5212 K and 6245 K.

## The 1100D

The Rebel T3 sample passes every acceptance limit, but its scene is barely
colourful enough (spread 7.3) and its D55 matrix has a 2-norm condition
number of 12.8, the worst of any Canon fit (usual fits: 2 to 6; #1583's
design called an R8 Mark II sample at 10.1 poorly constrained). A global
conditioning limit is not added: the shipped Fujifilm F770EXR and SL1000
fits are at 16 to 19, and the limit would strip them. The script instead
rejects that one sample by SHA-256 (`REVIEW_REJECTED`, with its reason). The
owner's own 1100D sample is colourful but shot at ISO 3200 under indoor
light, and misses its JPEG at 4.27 ΔE median. With no usable sample and no
same-sensor body with colour, the 1100D keeps refusing (#1874).

## Colour-data layouts

ExifTool's ColorData4 tables (versions 2 to 7 and 9) put the as-shot record
at word 63 and Daylight at word 83, each preset five words long (RGGB levels,
then the temperature), Shade, Cloudy and Tungsten after it. Version 10 names
two layouts: ColorData6 (1273 or 1275 words; the 600D and 1200D) with
Daylight at word 103, and ColorData7 (other lengths; the 1D X, 5D Mark III,
6D) with Daylight elsewhere. The script keys version 10 on its length, and
adds only the versions the samples confirm (7, 9, and 10 at those lengths).
On every sample the levels agree with ExifTool's reading (550D Daylight
2175 1024 1024 1570 at 5200 K, Tungsten 1556 1024 1024 2362 at 3200 K).

The codec's as-shot reader already reads versions 1 to 15 at word 63, so it
is unchanged.

## Not done

- sRAW / mRAW CR2s are not decoded; `read_raw` refuses them as before
  ("unsupported: subsampled lossless JPEG"). Follow-up #1875.
- EOS 1100D colour: follow-up #1874.
