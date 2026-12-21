# Proposal

## Why

Issue #1933. Follow-up of #1101 (CPU backend, budget 50 ms per press). Above
level 0, a Move press builds its backdrop from a reduced copy of the document.
When any visible layer would not reduce faithfully (layer effects, live type,
smart objects, fill content), the backdrop is currently composited exactly over
the on-screen patch and then reduced. At fit zoom on a 4000×4000 document that
is the whole canvas: 104 ms, against 4–6 ms for a faithful document. The
measured case is a small styled layer elsewhere in the document
(`move_gesture_profile` line `small styled layer elsewhere view press at fit
(level 4)`).

## What Changes

- Above level 0, when the backdrop or above-layer patch holds visible
  unfaithful leaf layers, each is rendered once at full resolution over its own
  reach and replaced by that plain raster in a copy of the document; the copy is
  then reduced through `FilterProxy`.
- The baked reduction is approximate where an effect or blend reads the layers
  below and at antialiased edges, and is marked as approximate in the preview
  code and spec.
- A visible group that itself carries effects cannot be baked; the patch keeps
  the exact full-resolution composite and halving fallback.
- The 50 ms Move press budget covers the small styled layer elsewhere at fit;
  the canvas-sized unfaithful layer case stays excluded.

## Capabilities

### Modified Capabilities

- `tools/move-press-responsiveness`: a backdrop a reduction would misdraw is
  reduced from baked per-layer rasters, and the small styled layer elsewhere at
  fit is inside the 50 ms Move press budget.
