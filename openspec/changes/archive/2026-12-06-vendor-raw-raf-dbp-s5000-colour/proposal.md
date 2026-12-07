# Proposal: colour for the DBP for GX680 and S5000, and the RAF decode fixes behind their misfits (#1742)

## Why

After #1739 three RAF bodies had no camera colour: the FinePix S100FS (its
only sample is at +2 saturation), the S5000 (two samples missed the 4 ΔE
gate, at 4.3 and 6.4) and the DBP for GX680 (4.7 ΔE). Checked against
LibRaw 0.22.1, the misses come from the reader, not the scenes:

- The DBP for GX680 stores its plane as eight tiles, read as rows; its
  active area came from records that describe the turned image.
- The FinePix S5500's word section was read as BGGR from its layout record;
  LibRaw reads it as RGGB, and the camera JPEG agrees.
- LibRaw corrects the recorded white-balance levels of the S2 Pro, S20 Pro,
  F700, S5000, S7000 and DBP by fixed red and blue factors; the reader did
  not, so the fit's white constraint was off for those bodies.

The corpus check also showed the FinePix S6000fd and S6500fd taking the
directory's inset, which LibRaw ignores for those models (pre-existing).

## Owner decisions (2026-12-06)

- Fix the DBP decode first, then refit it.
- The S5500 CFA is in scope: fix it and refit its row.
- Look for S100FS, S5000 and DBP samples on further sites; list files on
  sites that refuse scripted downloads for the owner to fetch by hand.
- The S6000fd / S6500fd area is fixed here and their row refitted.
- A body still without a passing Provia sample stays without colour,
  recorded in `PARITY.md`; #1742 closes without a follow-up.

## What changes

- The RAF reader untiles the DBP for GX680's word section, takes LibRaw's
  active area and orientation 6 for it, reads every word section's 2 × 2
  plane as RGGB, ignores the S6000fd's and S6500fd's inset, and scales the word-section as-shot levels of the bodies
  LibRaw corrects.
- The fitter applies the same correction to those bodies' presets.
- New fits: DBP for GX680 (1.24 ΔE), FinePix S5000 (3.1 and 1.5 ΔE).
  Refits: S5500 (1.75 → 1.53, now paired), F700 (3.37 → 1.99), S7000
  (2.4 → 1.13, now paired), S2 Pro (2.29 → 1.37), S6500fd (3.06 → 1.28,
  now paired; the S6000fd sample, rejected at 5.42, fits at 3.12 and is
  the row's source).
- Still without colour: the FinePix S100FS (no Provia sample at normal
  saturation).

## Capabilities

- Modified: `codec/vendor-raw-containers`, `codec/camera-matrices`.
