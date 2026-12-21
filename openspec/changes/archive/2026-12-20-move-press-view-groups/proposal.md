# Proposal

## Why

Issue #1101. With GPU compute off, a Move tool press on a large document still
stalls in the common cases the view preview (#1148) does not take. Measured on a
4000×4000 document on the CPU backend (`move_gesture_profile`, release build):

| Press | Time |
|---|---|
| one plain layer, fit (view preview) | 4 ms |
| one plain layer, 100 % (view preview) | 47–50 ms |
| one layer the view preview refuses (whole-document images) | 124 ms |
| a two-layer link set or selection (whole-document images) | 174 ms |

The release is already off the GUI thread (#1157): translate and commit take
under 1 ms. The press falls back to whole-document images for several layers, a
layer with effects, and, above level 0, any document holding one styled, type,
smart-object or fill layer anywhere, which is most real documents at fit zoom.
The owner set the budget at 50 ms for a press and a release.

## What Changes

- **A move group previews from the view.** Several selected layers or a link set
  take the view preview: the backdrop hides every member, and the moving image
  is the members composited together over the view's region at the presented
  level.
- **A layer with effects previews from the view**, sized by its effect reach,
  with its effect sizes scaled by the level as a shape's already are.
- **A backdrop a reduction would misdraw is composited exactly, then reduced.**
  Above level 0, a document holding type, smart objects, effects or fill layers
  no longer refuses the view preview: its backdrop and above-layer patch are
  composited at full resolution over the on-screen patch and reduced, as the
  display pyramid is.
- **A plain layer's moving image at 100 % reads its pixels directly**, without a
  reduced copy at scale 1.
- **A small move group composites only its union**, not the whole document.

## Measured result

4000×4000, CPU, release build:

| Press | Before | After |
|---|---|---|
| one plain layer, 100 % | 47–50 ms | 24 ms |
| two-layer group, fit / 100 % | 174 ms | 5 / 24 ms |
| styled layer, fit | 124 ms | 6 ms |
| styled layer, 100 % | 124 ms | 79 ms |
| small styled layer elsewhere, fit / 100 % | 124 ms | 104 / 35 ms |
| canvas-sized styled layer elsewhere | ~300 ms | ~260–320 ms |
| release | < 1 ms | < 1 ms |

## Not in this change

Type and smart-object layers in the moving group keep the full-resolution
preview: a type layer is already sized by its ink (#1148), and a smart object is
rendered from its source.

Three cases stay over the budget and are tracked separately, by owner decision:

- #1934: a styled moving layer at 100 % renders its effects over the view and
  its margin, about 9 ns a pixel.
- #1933: at fit, a document holding a layer a reduction would misdraw composites
  its backdrop exactly over the whole canvas; one exact 16 MP composite is 54 ms.
- #1932: a region composite renders a styled layer's whole effect, so a
  canvas-sized styled layer costs about 230 ms for any region.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/move-press-responsiveness`: the view preview takes move groups, layers
  with effects, and documents a reduction would misdraw; a small group
  composites only its union.

## Impact

The app's Move preview only (`impl_transform/session/view_preview.rs`,
`preview.rs`, `move_preview.rs`, `impl_transform/mod.rs`). No bridge, C++ or
engine change: the canvas already draws scaled preview images.
