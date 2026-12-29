# Design: bristle-preview-tilt-abr

## Shapes and ranges

`BristleShape` keeps indices 0-5, which saved options and recorded actions hold,
and appends the four missing shapes. `from_abr_code` maps Photoshop's order. The
former Round profile is domed and the former Flat profile is straight, so they
are Photoshop's Round Point and Flat Blunt. Existing length and width formulas
extend linearly, so values up to 100 % paint the same pixels as before.

## Projection

`Dynamics::bristle_lean` turns the effective tilt into a canvas vector, scaled by
Tilt Scale, with length 1 at 90 degrees. Each dab carries it in
`StrokeConfig::bristle_lean`. The roots stay on the stroke's cross-section; the
tracks turn toward the lean and lengthen by up to double. `leaned_reach` widens
the saved box to match. A bristle tip no longer uses `projected_tip`, whose
flattening it ignored and whose turn read only the X tilt.

Limits: the reduced-level preview of a very large brush does not show the lean
until the stroke commits, and recorded actions carry no tilt.

## Preview

`docs/07-color-painting/bristle-brushes.md` proposes a GPU item with a static
fallback. The app has no Qt Quick or OpenGL widget, and the head has at most 64
strands, so the engine projects them and `BristlePreview` paints them with
`QPainter`. This departs from the OpenGL requirement and gives every machine the
turnable view. It follows the settings and Brush Pose overrides, not the live pen.

## ABR

A `dBrush` tip becomes `Payload::Bristle`, which keeps the whole descriptor so
unapplied keys survive. `bristle_settings` reads the typed values. A percent unit
or integer is a percentage; a bare float is a fraction. A tip with an unknown
shape or a missing setting is skipped and reported. `clumping` and the dynamics
blocks are kept but not applied, and reported. `physics` is kept only.
