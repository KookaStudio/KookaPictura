# Design

## Context

`ImageView::paintEvent` draws the live selection preview in document space after
the present crop. The preview is currently a solid white polyline under an
animated black dashed pen (`antsPhase_`, eight-step pattern). The issue asks for
that pair to be chosen from the displayed image locally. The canvas already has
the displayed pixels in hand: the present crop for a document canvas, or the
stored image for a simple canvas.

## Goals / Non-Goals

**Goals:**

- Pick the outline base and dash colours from the pixels actually drawn under
  each part of the lasso trace.
- Keep the animated marching-ants look.
- Keep the change confined to the three lasso previews.
- Make the colour rule testable without a window and the rendered result
  testable through the existing Qt canvas fixture.

**Non-Goals:**

- Changing marquee, patch, content-aware-move, or committed-selection drawing.
- Changing selection geometry, rasterisation, combine modes, or history.
- Adding an engine API, dependency, or persisted setting.

## Decisions

### D1. Sample the present surface, not the source document

The adaptive preview samples the same image the paint just drew: the cached
level crop for a document canvas, the single-channel image when a channel view
is active, or the stored image for a canvas without a level provider. A small
mapping (`image`, document rect, pyramid level) is recorded for the duration of
one paint and maps a document point to the sampled pixel. This keeps the
outline in step with the displayed composite instead of reading a layer or the
full-resolution document.

If no displayed surface is available (for example a filter preview replaces the
composite), the adaptive preview falls back to white, the old base colour.

### D2. Choose a base and a dash colour per local sample

`ImageView::lassoOutlineColorsFor(background)` returns a `base` and a `dash`:

1. Convert the background to HSV and use its HSL lightness as the approximate
   luminosity.
2. Low saturation (`S < 0.15`): compare the WCAG contrast ratio of black and
   white against the background and choose the stronger as `base`; the other is
   `dash`. This keeps grey and near-grey on a neutral stroke, including
   mid-grey where black wins.
3. Saturated and dark (`L < 0.33`): `base` is white.
4. Saturated and light (`L > 0.67`): `base` is black.
5. Saturated midtone: `base` is the complementary hue at full saturation and
   value.
6. `dash` is black or white, whichever contrasts more strongly with `base`.

The thresholds are starting points from the issue and deliberately approximate;
the visible local contrast is the requirement.

### D3. Draw in short device-space chunks

A long polygonal segment can cross several bands. The renderer splits each
preview segment into chunks of about six device pixels. Each chunk samples the
background once at its midpoint, draws its solid base piece, and then draws the
marching-ants dash intervals that fall inside it in the contrasting dash colour.
The dash phase stays continuous along the loop because the walk keeps a running
device-space length and uses `antsPhase_` as the global offset.

This preserves the current eight-step, four-on/four-off animation while letting
the colour change along a single segment.

### D4. Mark only lasso previews adaptive

`setLassoPreview` / `setLassoShapePreview` set an adaptive flag on the existing
selection-preview state. The marquee, elliptical marquee, patch, and
content-aware-move paths keep calling the non-adaptive setters. Clearing the
preview clears the flag.

## Risks / Trade-offs

- Sampling the displayed level crop is a nearest-pixel read, not an exact
  resampled colour. Chunks are short, so a boundary can land one chunk off; the
  line still changes colour within a few screen pixels of the boundary.
- Drawing per-chunk base pieces and manual dash intervals adds a small amount of
  paint work proportional to trace length. Sampling stays once per chunk and
  the dash walk is linear.
- The complementary-hue rule is approximate and cannot claim Photoshop parity;
  it is a local-contrast heuristic for the live preview only.

## Migration Plan

Add the colour rule and renderer, route the three lasso tools to the adaptive
setters, add the Qt tests, then run the focused selection suite and the full
build. No stored data or public engine API changes, so rollback is a source
revert.
