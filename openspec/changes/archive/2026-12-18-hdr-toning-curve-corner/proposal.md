# Proposal

## Why

CS6's Local Adaptation method has a fourth control group, the **Toning Curve
and Histogram**: an editable curve over the HDR image's luminance histogram
(red ticks every 1 EV) with a **Corner** option that makes the curve angular
at a point. #909 shipped the nine numeric Local Adaptation controls and left
the curve as a recorded ceiling (parity row IMG-5 PARTIAL, #1794).

## What Changes

- `HdrToningParams` gains an optional Toning Curve: 256 output samples over
  the image's log-luminance (EV) axis. The 8-bit HDR Toning filter and the
  f32 HDR Conversion Local Adaptation both remap each pixel's luminance
  through the curve before the base/detail tone map (owner decision: the
  axis is the original HDR luminance, so the histogram and the curve agree).
  The kernel is an approximation of CS6's closed operator.
- `pictura_core` provides the EV axis (whole-EV bounds from the image's
  luminance), the luminance histogram on that axis, and the curve gain.
- `CurveWidget` learns per-point corner flags: a corner point splits the
  slope-limited monotone spline into independent pieces, so the curve is
  angular there. It can draw red EV ticks along the bottom.
- A shared Toning Curve page (curve, Input/Output of the selected point,
  per-point Corner, Reset) is added to the HDR Toning dialog and the HDR
  Conversion dialog's Local Adaptation page. Both show the source's EV
  histogram, read once before any preview. Presets load the identity curve
  (`ponytail:` CS6 preset curves are unknown); a curve edit drops the
  preset to Custom.
- Merge to HDR Pro keeps its post-tone curve and operator (owner decision)
  but uses the shared page, so its Corner becomes per-point. Presets save
  per-point flags in `toneCorners`; an older preset's `toneCorner: true`
  loads with every interior point a corner.

## Capabilities

- `color/hdr-toning` — ADDED: Local Adaptation Toning Curve; HDR Toning
  dialog Toning Curve page.
- `color/hdr-conversion` — MODIFIED: the dialog and the Local Adaptation
  method carry the Toning Curve instead of recording it as a ceiling.
- `imaging/hdr-merge` — MODIFIED: per-point Corner on the tone curve.
