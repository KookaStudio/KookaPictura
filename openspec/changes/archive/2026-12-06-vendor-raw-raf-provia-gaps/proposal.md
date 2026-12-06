# Proposal: colour for the Fujifilm RAF bodies still without a Provia fit (#1739)

## Why

#1622 fitted Fujifilm camera-JPEG matrices only from Provia / Standard JPEGs
at normal saturation. Sixteen bodies were left without colour: no usable
sample on raw.pixls.us (the six X-Trans III bodies, S100FS, F600EXR, X20,
X-A10, X-A3), a sample that missed the 4 ΔE gate (F900EXR, S5000, DBP for
GX680), a scene with too little colour (S2 Pro), and the HS10, whose sensor
data the reader refused.

## Owner decisions (2026-12-06)

- Look for samples beyond raw.pixls.us; check each file's film simulation
  and saturation before fitting. Fit-only files are never committed;
  `camera-jpeg-fits.json` records each file's name and SHA-256.
- Keep the 4 ΔE gate; a body without a better sample stays without colour.
- Add HS10 reader support in this change.
- Same-sensor proxies approved: X-H1, X-Pro2, X-E3, X100F and X-T20 ← X-T2;
  F600EXR ← F550EXR; F900EXR ← HS50EXR; X-A3 ← X-A5; X-A10 ← X-A2.
- Close #1739 and open a follow-up for what still has no colour.

## What changes

- The RAF reader accepts packed data that runs past its last row by less
  than a row (the HS10 records 3248 such bytes), and reads the HS10's plane
  (3664 wide, no `0xC000` record) as BGGR, as LibRaw 0.22.1 does. Its
  layout record names RGGB, and an RGGB demosaic missed the camera JPEG at
  5.06 ΔE; BGGR fits at 1.96.
- New fits: FinePix HS10 (raw.pixls.us), X20, S2 Pro (rawsamples.ch), X-T2
  (raw-files.com, Provia).
- Nine new same-sensor proxies (above).
- Still without colour, for the follow-up: FinePix S100FS (no Provia
  sample at normal saturation), S5000 (two samples miss the gate) and the
  DBP for GX680 (its one sample misses the gate).

## Capabilities

- Modified: `codec/vendor-raw-containers`, `codec/camera-matrices`.
