# Design

## Context

`CropOptions` already stores an image-space `pivot_`, but it is invisible and
only re-seated to the box centre whenever the angle changes
(`crates/pictura-app/cpp/tools.cpp`). The Crop tool rotates about the box centre
(`rotationCentre()` in `crates/pictura-app/cpp/tool_crop.cpp`), the box geometry
helpers live in `crates/pictura-app/cpp/crop_grip.h`, and the overlay paints in
`crates/pictura-app/cpp/image_view_overlays.cpp`
(`paintCropGroupOverlays`).

## Goals / Non-Goals

**Goals:**
- A visible pivot marker on the preview and active crop boxes.
- A free pivot drag in the active state with nine-anchor snapping.
- Rotation, straighten commit, and options-bar aspect-ratio changes use the
  pivot.
- Keep the change testable in the existing Qt Test and guiless helpers.

**Non-Goals:**
- Making the preview's pivot draggable; the preview keeps its draw/adopt press
  semantics, so the marker is informational until the crop is active.
- Snapping the pivot to canvas or layer edges (the issue specifies the nine box
  anchors only).
- Changing the free-transform pivot or the perspective-crop quad.

## Decisions

- **Pivot coordinates stay in image/content space.** The commit already passes
  `crop_->pivot()` with `effectiveBox()`, so keeping it there avoids touching the
  Rust crop path. The overlay and pointer work in box/overlay space, so the tool
  maps with `pivot + contentOffset_`. This also fixes the Modern pan preview:
  the straighten preview now receives the shifted pivot it is drawn around.

- **Pivot is placed on box creation, not on every box change.** `reset`, a new
  box draw, and `resetCropBox` set the pivot to the new box centre. Moving or
  resizing an existing box leaves it alone. This preserves the existing
  `lcs_move_keeps_content` contract and the `movingTheBoxKeepsThePivot` test.

- **Pivot wins over the box body and handles in the active state.** The marker
  is the more specific target; a pivot snapped to a corner therefore drags
  rather than resizes. The preview state does not test the marker, preserving
  click-to-adopt and draw-from-centre.

- **Geometry helpers in `crop_grip.h`.** `cropPivotAnchors`, `snapToAnchors`,
  `snapCropPivot`, and `fitRatioAbout` are pure and unit-tested in
  `tst_crop_grip`; the tool only maps pointer positions and owns the gesture.

- **A separate `setCropPivot` on `ImageView`.** `setCropStraighten` already
  carries the preview rotation and existing tests call it directly; a separate
  pivot visibility flag keeps the marker out of those frames while letting the
  tool show it at zero angle.

- **Classic turned boxes.** The pivot is invariant under the box turn, so the
  marker is painted at the pivot and snapping uses the displayed (turned) box
  anchors. Dragging the pivot of a turned Classic box swings the box about the
  new pivot, which is the rotation the box represents.

## Risks / Trade-offs

- [Existing tests drag a box from its centre, which is now the pivot] → Update
  those drags to start off the marker; the pivot hit radius is 5 screen px so
  ordinary inside drags away from the centre are unaffected.
- [A corner pivot makes the resize handle hard to grab] → Accepted; move the
  pivot first. The marker is the explicit, smaller target.
- [Classic snapping to a moving turned box is niche] → The anchors are computed
  from the current pivot; tests cover the axis-aligned Modern and Classic
  zero-angle cases.
- [Ratio changes now scale about the pivot instead of the opposite corner] →
  This is the requested behavior; existing tests only assert the resulting ratio
  and target, not the old anchor position.

## Migration Plan

No migration: in-session tool state only.

## Open Questions

None.
