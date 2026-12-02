# Design: awa-auto-smart-filter

## Slots

The `adaptive-wide-angle` kind keeps its seven slots and adds seven:

| Slot | Meaning |
|---|---|
| 0 | Correction: 0 Fisheye, 1 Perspective, 2 Full Spherical, 3 Auto |
| 1–5 | Scale %, Focal Length, Crop Factor, offset x, offset y |
| 6 | kept constraint set id (0 none) |
| 7 | Auto's lens profile id (0 none) |
| 8–13 | Auto's distortion coefficients `c1 … c6` |

Auto builds a Perspective lens whose `AwaParams::distortion` is the profile's
polynomial: an undistorted point at radius `r` (on the half-diagonal) shows
the source radius `r · (1 + c1 r + … + c6 r⁶)`, the convention
`LensModel::distortion` uses. `Lens::dir` inverts it by Newton's method;
`Lens::source` and the base projection apply it, so constraints trace and the
mesh solves on the corrected geometry. Storing the coefficients rather than
only the id keeps a stored record renderable when the profile is not
installed; the id is kept so the workspace can name it.

ponytail: Auto is the profile's radial distortion over a rectilinear lens.
Adobe's Auto also uses the profile to bend constraints and choose the
projection; that model is closed. Lensfun profiles of fisheye lenses are
skipped by the loader, so Auto never meets one.

## Matching

The session matches as Auto-Align's Lens Correction pass does: EXIF Make,
Model and Lens Model through `match_lens_profiles`, the sub-profile by focal
length, aperture and distance, coefficients resolved for the camera's crop.
Only the distortion is used.

## Smart Filter record

`FilterStep` gains `resources: Vec<Vec<f64>>`, written as `Rsrc` (a list of
lists of doubles) only when non-empty, so every existing record encodes
byte-for-byte as before. An AWA step carries one list per constraint:

```
[polygon (0|1), orientation (0 Unfixed, 1 Horizontal, 2 Vertical, 3 Fixed),
 angle (radians, Fixed only), x0, y0, x1, y1, …]   points as layer fractions
```

`AwaConstraint::to_record` / `from_record` own the layout. The render crate
builds a step through a `StepResources` seam that serves the step's own
constraints for any id, so slot 6 is irrelevant inside a record (it is written
as 0). The keys are Pictura-only, as the generic record's are.

Re-edit: `layer_smart_filter_params` registers a stored AWA step's
constraints in the session's kept sets and hands the dialog slot 6 naming
them, so the ordinary `runFilterDialog` → `load` path restores them. The
commit (`smart_commit`) resolves slot 6 back to the constraint list and writes
it into the step.

## Smart Object source

`awa_begin` on an embedded Smart Object reads `smart_chain_input(doc, path,
upto)`: the rendered smart source with the enabled filters before `upto`
applied (`upto` is the re-edited index, else the chain's length), so the
workspace never corrects the baked proxy.

## Rotation handles

For the selected line constraint the canvas places two rotation handles on
its output chord at ¼ and ¾. Dragging one turns the chord about its middle:
the angle is `atan2` from the middle to the pointer (plus π for the handle on
the first half). The session fixes the constraint at that angle
(`awa_rotate`); with `S` held it snaps to Horizontal or Vertical, whichever
the angle is nearer. While dragging the canvas draws the circle (the chord's
half-length about its middle) and the line in green.

ponytail: the handle placement and the circle are approximations of CS6's
look, which the sources describe but do not measure.

## Save/Load Constraints

A text file, one constraint per line, points as layer fractions so a set
moves between layer sizes:

```
# Pictura Adaptive Wide Angle constraints 1
line unfixed 0.1 0.2 0.8 0.25
line fixed 0.5236 0.1 0.6 0.9 0.6
polygon 0.1 0.1 0.9 0.1 0.9 0.9 0.1 0.9
```

Orientation words are `unfixed`, `horizontal`, `vertical`, `fixed <angle>`.
Loading replaces the set; a file with no valid header, a malformed line, or a
point outside 0–1 is refused whole, leaving the set unchanged. Extension
`.pwac`. Adobe's constraint file format is undocumented, so no interop is
claimed.

## Detail view

`AwaDetail::showAt` takes the canvas's constraint paths (display
coordinates) and paints them, at the Detail view's 100 %, into its image in
their state colours when Show Constraints is on.
