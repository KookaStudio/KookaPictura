# Design: vendor-raw-raf-colour-remaining

## Samples

113 RAFs from raw.pixls.us (one directory per body, up to two files each,
more where a body's first files failed), kept outside the repository under
`~/Downloads/PHOTOSHOP/RAW/FujiFilm` and gathered by symbolic link into one
directory for the fit run. The CIE's D65 CSV link answered 404 on
2026-12-06; the same standard values from colour-science 0.4.4 reproduce
master's tables byte for byte, which confirms them.

## Film simulation

Each sample's JPEG Exif has a maker note: `FUJIFILM`, a little-endian offset
from the note's start, then an IFD whose offsets also count from the note's
start. `0x1401` (film mode) is 0 for Provia / Standard and `0x1003`
(saturation) 0 for normal (ExifTool's Fujifilm tables). Bodies older than
the film-simulation menu record neither and render as standard. The reader
agrees with ExifTool on all 113 samples.

Why it matters: a matrix fitted to a Velvia JPEG reproduces Velvia, and
Classic Chrome's muted palette pulls the matrix toward grey. Checking
proxies showed the spread directly: the X-E2 (Classic Chrome) matrix missed
the Provia X100T JPEG by 21.8 ΔE median.

## Proxies

A proxy is the fitted row of a body with the same sensor, copied under the
proxy's model key. Each source fits from a Provia sample.

| Sensor | Fitted source | Proxies |
|---|---|---|
| 16 MP X-Trans CMOS | X-M1 | X-Pro1, X-E1 |
| 16 MP X-Trans CMOS II | X-E2S | X-E2, X100S, X100T |
| 26 MP X-Trans CMOS 4 | X-T30 | X-T3, X100V, X-E4 |
| 40 MP X-Trans CMOS 5 HR | X-T5 | X-H2, X100VI |
| 102 MP medium format | GFX 100 | GFX100S |
| 51 MP medium format | GFX 50S | GFX50S II |
| 16 MP APS-C Bayer | X-A2 | X-A1 |
| 24 MP APS-C Bayer (PDAF) | X-A5 | X-T100 |
| 24 MP APS-C Bayer | X-A7 | X-T200 |
| 12 MP 2/3-inch EXR CMOS | X10 | X-S1, XF1 |

Scored against the target's own JPEG, proxies of Provia targets reproduce
it at 0.5 (X-E4), 0.9 (X100VI), 3.0 (X-S1) and 3.4 ΔE (XF1) median. Two
fits of one sensor from different scenes can still differ by several ΔE
(X-T30 against the X-T4's matrix: 5.5), so a proxy is no less approximate
than a body's own fit.

## Table file

With the new rows the camera-JPEG table would pass the 1200-line cap, so
Fujifilm's rows go to `fujifilm_camera_jpeg_matrices.rs`, as Sony's went to
their own file. The lookup chains it last; no make appears in two tables.
