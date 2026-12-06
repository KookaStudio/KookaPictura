# Proposal: colour for the remaining Fujifilm RAF bodies (#1622)

## Why

#1473 and #1621 fitted camera-JPEG matrices for 24 Fujifilm bodies. Every
other RAF body, the compressed-RAF bodies #1620 made readable included,
opens as unsupported camera colour. Fitting the remaining bodies also showed
that a Fujifilm camera JPEG carries the film simulation it was shot with:
seven existing rows (X-A1, X-H1 and X-Pro1 from Velvia JPEGs, X-E2, X-T2 and
X-T3 from Classic Chrome ones, S100FS at high saturation) put that look into
the body's default raw colour.

## Owner decisions

- 2026-11-27: fit every body raw.pixls.us has a sample of (downloaded
  outside the repository, never committed; `camera-jpeg-fits.json` records
  each file's name and SHA-256); same-sensor sibling proxies are allowed for
  verified pairs, documented as approximate; fit against the RAF's JPEG
  section, never the Exif thumbnail. Close #1622 and open a follow-up for
  what still fails.
- 2026-12-06: Provia only. The fitter rejects a RAF whose JPEG is not Provia
  / Standard at normal saturation, existing rows included; those bodies take
  a Provia same-sensor proxy where one exists and otherwise lose colour to
  the follow-up. Approved proxies: X-E4, X100VI; X100S, X100T, X-T20; X-E1;
  X-S1, XF1.

## What changes

- `fit-camera-jpeg-matrices.py` reads the film simulation (`0x1401`) and
  saturation (`0x1003`) from the Fujifilm maker note in the JPEG's Exif and
  rejects any but Provia / Standard at normal saturation. Regional names
  share their body's fit (S5200 the S5600's, S6000fd the S6500fd's, HS30EXR
  the HS33EXR's).
- `gen-camera-matrices.py` regains camera-JPEG proxies (`JPEG_PROXIES`,
  removed in #1583) and writes the Fujifilm rows to their own file,
  `fujifilm_camera_jpeg_matrices.rs`, which the lookup chains after the
  others.
- 45 Fujifilm bodies take their own fit (21 new), 3 regional names share
  one, and 17 bodies take a same-sensor proxy. The F700, S3 Pro and S5 Pro
  are refitted on the camera RGB the #1648 SR merge now reads.
- Without colour, for the follow-up (#1739): the X-Trans III bodies (X-T2, X-H1,
  X-Pro2, X-E3, X-T20, X100F: no Provia sample at normal saturation), the
  S100FS, F600EXR, X20, X-A10, X-A3, S5000, F900EXR, S2 Pro, the DBP for
  GX680, and the HS10, whose sensor layout the reader refuses.

## Capabilities

- Modified: `codec/camera-matrices`.
