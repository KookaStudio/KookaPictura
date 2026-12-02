# Proposal: awa-auto-smart-filter

## Why

Issue #891 (follow-up to #346). Adaptive Wide Angle ships Fisheye,
Perspective and Full Spherical with line and polygon constraints, but defers
CS6's Auto correction from a lens profile, Smart Filter re-edit, constraint
rotation handles, the Save/Load Constraints fly-out, and the Detail view
drawing the constraints (`docs/06-filters/adaptive-wide-angle.md`,
FILT-094; parity gap FILT-7). The lens-profile database those need shipped
with Lens Correction (#932), so Auto can now match a profile.

Panorama correction stays deferred: it needs the panorama metadata Photomerge
writes, and Photomerge is not built (#619). It moves to its own issue.

## What Changes

- **Auto.** When an installed lens profile matches the image's EXIF, the
  Correction menu offers Auto first and opens on it. Auto is a rectilinear
  lens whose radial distortion the profile undoes before the projection; the
  workspace hides Focal Length, Crop Factor and As Shot while Auto decides
  them. The kind's slots grow from 7 to 14: the profile id and its six
  distortion coefficients, so a commit, Last Filter and a stored Smart Filter
  render without the profile database.
- **Smart Filter.** Adaptive Wide Angle becomes smart-capable. On a Smart
  Object it attaches the generic Pictura record, whose step now carries the
  constraint list under a Pictura-only `Rsrc` key, so the constraints survive a
  save and reopen. Re-editing reopens the workspace on the Smart Object's
  source (the filters below it applied) with the stored constraints.
- **Rotation handles.** A selected line constraint shows two rotation handles;
  dragging one turns the constraint about its middle and fixes it at that
  angle (green), with the circle it turns on drawn while dragging. Holding
  `S` snaps it to Horizontal or Vertical.
- **Save/Load Constraints.** A fly-out menu beside the options saves the
  constraints to a Pictura text file and loads them back, replacing the
  current set.
- **Detail view.** The Detail view draws the constraints in their state
  colours when Show Constraints is on.

## Capabilities

### New Capabilities

- `imaging/adaptive-wide-angle-auto`: profile matching, the Auto correction,
  and its slots.
- `imaging/adaptive-wide-angle-smart-filter`: the record's constraint list,
  the smart apply, and the re-edit.
- `imaging/adaptive-wide-angle-constraint-editing`: rotation handles, the
  Save/Load Constraints fly-out and file, and the Detail view's constraints.

## Impact

- `pictura-codec` (`pictura_filter`: `FilterStep::resources`),
  `pictura-filters` (`distort/adaptive_wide_angle`: distortion, constraint
  records and file text; catalogue row, build, `smart_capable`),
  `pictura-render` (`smart_filter.rs`: step resources; the chain input a
  dialog reads), `pictura-app` (AWA session, `smart_apply.rs`,
  `layers_smart_filters`, `awa_dialog`, `awa_canvas`, `awa_detail`).
- The kind's arity moves from 7 to 14; Last Filter slots are in-process only,
  so no stored data migrates.
- `ROADMAP.md`, `PARITY.md`, `docs/dev/doc-code-parity-gaps.md`,
  `docs/dev/STATE.md`; Panorama gets a follow-up issue.
