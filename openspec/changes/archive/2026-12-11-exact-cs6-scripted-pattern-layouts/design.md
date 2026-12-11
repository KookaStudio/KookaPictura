# Design

## Context

`pictura_paint::bucket::scripted_pattern_at_center` currently maps a document
pixel to a tile pixel with five closed-form approximations. #1806 requires the
layouts to match CS6, whose Deco algorithms are closed. `CONTRIBUTING.md`
forbids using Adobe source (including the shipped Deco `.js`), so the change is
driven entirely by black-box captures from a real Photoshop install. The committed set is CC 2015;
Photoshop CS6 was not available, and the five scripts are assumed unchanged.

The capture kit already lives at
`crates/pictura-paint/tests/fixtures/cs6-scripted/`: a 7x5 opaque tile whose
pixels each encode their own `(x, y)` and four corner markers, a capture
protocol, and `scripts/cs6_scripted_capture.py`, which validates the exports and
writes raw interleaved RGBA8 fixtures plus a manifest.

## Goals / Non-Goals

**Goals:** fit placement, rotation, mirroring, gap structure and any colour
variance for the five scripts to the committed captures; keep the output
deterministic from a fixed seed; keep work and allocation bounded; preserve the
existing fill transaction, selection/blend/opacity/transparency behavior, action
replay and UI.

**Non-Goals:** Adobe Deco source or third-party scripts, new script parameters
in the Fill dialog, `.pat` export, and parity claims for captures that are not
committed.

## Decisions

**D1 — Capture the reference, do not infer it.** The source tile, canvas sizes
(256x256 and 257x193), fill settings and naming are fixed by the capture
protocol. The even/odd pair separates a document-origin anchor from a
document-center anchor. The plain (unscripted) fills are the tiling baseline.

**D2 — Replace ad-hoc formulas with a stamp model.** A layout is a deterministic
`Vec<Stamp { top_left, rotation_quarter_turns, mirror, scale, variance }>` over
the target rectangle, rasterized into the existing `BucketPaint::Scripted`
sample path. A stamp list makes placement and orientation directly comparable to
the captures and keeps the per-pixel work bounded by the number of stamps and
the tile area. A per-pixel sampler may remain as the rasterizer, but the
geometry it samples comes from the fitted stamp model, not a hand-written
formula.

**D3 — Fit, then freeze.** For each script, fit its parameters to the committed
captures:
- Brick: row pitch, per-row stagger and any vertical slant.
- Cross Weave: cell size and the alternating quarter-turn sequence.
- Random: cell size, placement jitter, size jitter, rotation distribution and
  seed behavior.
- Spiral: center, pitch, angular step and outward direction.
- Symmetry: center/axes, mirror or rotational symmetry and any per-arm jitter.
Colour variance, if the captures show it, becomes a deterministic per-stamp hash
with the fitted amplitude. The fitted constants are committed with the captures
and a comment naming the fixture set they were fitted to.

**D4 — Oracle metrics match the determinism of the source.** Brick, Cross Weave,
Spiral and Symmetry are compared per pixel after classifying both the capture
and our render to the nearest source-tile pixel in RGB; the test asserts
agreement of alpha presence, classified tile pixel and mean colour distance.
Random Fill, and any other script the captures show to be non-deterministic, is
compared by its statistical envelope instead: coverage/gap ratio, stamp-size and
orientation histograms, and nearest-neighbour spacing. Our own output is always
replayed twice and asserted identical.

**D5 — Bounded work and fixed seed stay first-class.** Stamp generation uses
checked arithmetic, a fixed seed and the existing
`scripted_pattern_work_admitted` gate; an over-budget request is refused before
the document changes, as today. The fitted samplers are trig-heavy, so the gate
admits up to 8 Mpx: the release profiling test measures Random at about
525 ns/px, keeping the worst script near four seconds. No allocation is
proportional to an unvalidated document dimension.

**D6 — Missing captures do not weaken the suite.** The capture oracle reads the
committed `.rgba` fixtures directly, so it runs in CI without ImageMagick or
Photoshop. The normalization script is a fixture-maintenance tool only. Existing
bounds, edit and cancel tests remain.

## Risks / Trade-offs

- Colour management or PNG export may shift captured colours → nearest-tile
  classification with a distance ceiling, not exact RGB equality.
- Rotated stamps may be resampled by Photoshop (nearest vs bilinear) → tolerance is
  stated as visual similarity, not bit equality; the classification ignores
  interpolated edge pixels.
- Photoshop Random Fill may not be reproducible even with a fixed seed → the oracle
  uses the statistical envelope and only our implementation promises fixed-seed
  determinism.
- A fitted constant may overfit one capture pair → both canvas sizes are checked,
  and the tile is asymmetric in both axes.

## Migration Plan

No persisted format changes: recorded fills already carry the tile snapshot and
script id, and the Fill dialog's five script ids are unchanged. Rolling back
restores the approximation functions without touching stored actions.
