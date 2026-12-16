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
| EOS 550D | EOS_550D__IMG_4047.CR2 | 7 | 487 | 2.81 / 7.32 | 25.6 | fitted, pair |
| EOS 60D | EOS_60D__IMG_2014.CR2 | 9 | 508 | 1.26 / 2.43 | 7.0 | fitted, D55 alone (pair does not read back) |
| EOS 1200D | EOS_1200D__IMG_0008.CR2 | 10 | 316 | 0.62 / 1.40 | 3.1 | rejected (too grey) |
| EOS Rebel T5 (1200D) | EOS_Rebel_T5__IMG_0764.CR2 | 10 | 254 | 1.04 / 2.42 | 12.4 | fitted, pair; the 1200D's row |
| EOS 1100D | EOS_1100D__IMG_0962.CR2 | 9 | 516 | 0.27 / 0.52 | 4.5 | rejected (too grey) |
| EOS Rebel T3 (1100D) | EOS_Rebel_T3__IMG_0294.CR2 | 9 | 321 | 1.13 / 2.48 | 7.3 | passes the limits; rejected on review (see below) |
| EOS 1100D | RAW_CANON_EOS_1100D.CR2 (owner) | 9 | 247 | 4.27 / 9.25 | 17.3 | rejected (median over 4; ISO 3200 indoors) |
| EOS 7D | owner sRAW1 / sRAW2 | — | — | — | — | not fittable: sRAW holds no mosaic |

A sample written under a regional name stands for its body, so the Rebel T5
fit is the 1200D's row and carries Rebel T5 and Kiss X70.

### The 1100D

The Rebel T3 sample passes every acceptance limit, but its scene is barely
colourful enough (spread 7.3) and its D55 matrix has a 2-norm condition
number of 12.8, the worst of any Canon fit (usual fits: 2 to 6; #1583's
design called an R8 Mark II sample at 10.1 poorly constrained). A global
conditioning limit is not added: the shipped Fujifilm F770EXR and SL1000
fits are at 16 to 19, and the limit would strip them. The script instead
rejects that one sample by SHA-256 (`REVIEW_REJECTED`, with its reason), so
a rerun reproduces the table. The owner's own 1100D sample is colourful but
shot at ISO 3200 under indoor light, and misses its JPEG at 4.27 ΔE median.
With no usable sample and no same-sensor body with colour, the 1100D keeps
refusing; a follow-up issue asks for a sample.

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

## The 7D proxy

The 7D's sensor is the 18 MP APS-C CMOS of the 550D, 600D, 60D and 1200D.
Only the 600D has published sensitivities, so the 7D takes the 600D's
spectral rows (illuminants 17 and 21) through the generator's `PROXIES`
list, like the Nikon D100.

## Not done

- sRAW / mRAW CR2s are not decoded; `read_raw` refuses them as before
  ("unsupported: subsampled lossless JPEG"). Follow-up #1875.
- EOS 1100D colour: follow-up #1874.
