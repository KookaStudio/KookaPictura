# Design

## Mesh file

Little-endian, no padding:

| Offset | Type | Field |
|---|---|---|
| 0 | 8 bytes | magic `KPLQMESH` |
| 8 | u32 | version, `1` |
| 12 | u32 | layer width, 1 to 300,000 |
| 16 | u32 | layer height, 1 to 300,000 |
| 20 | u32 | cell: layer pixels per node, the value Pictura picks for that layer size (2, 4 or 8) |
| 24 | u32 | columns, `ceil(width / cell) + 2` |
| 28 | u32 | rows, `ceil(height / cell) + 2` |
| 32 | f32 pairs | inverse offset `(dx, dy)` per node, row-major |

The reader checks the header and the exact file length before it allocates, so a
short file cannot ask for a large mesh. An offset that is not finite, or is
larger than any stroke could produce, marks the file damaged; that also bounds
the Show Mesh tracer. The freeze mask and the processing rectangle are not
stored: Load Last Mesh already keeps the session's own, and Load Mesh does the
same. A mesh for another size goes through `scaled_to`.

Writing uses the app's atomic writer, so a failed save leaves an earlier file.

## Mask sources

`lens_blur_depths` already turns transparency, a layer mask and the selection
into a layer-sized plane. That part becomes a shared function. The engine reads
the plane at each node's pixel and combines it with the node's freeze. Coverage
255 means frozen, following the Help's "adds selected pixels in the channel to
the current frozen area". Invert is `f + c - 2fc`, which swaps frozen and thawed
where the source is fully selected.

## Quick Mask mode

Entering Quick Mask moves the selection into the mask's coverage, and filters
then edit that coverage. Liquify takes the layer instead: `liquify_begin` accepts
the mode for a visible, unlocked, ordinary pixel layer, and `commit_filters`
sends a Liquify filter down the layer path under the same test. The worker's
history state does not know about the Quick Mask, so publishing records the
coverage on it; undo and redo then keep the mask.

## Pin Edges

A brush option, not mesh state. Each dab's strength is multiplied by a weight
that is zero within two nodes of the frame's border pixels, the reach of the
Catmull-Rom mesh read, and ramps to one over half the brush radius (at least
four nodes). Border pixels therefore stay bit-identical. The Reconstruct tool is
exempt, since it only moves toward the original. The ramp is tuned by eye.

## Live Reconstruct

The session keeps the mesh from before the prompt. Every amount is applied to
that mesh, not to the previous preview, so amounts do not compound. OK records
one undo step; Cancel puts the mesh back.

## Gestures

The pressed modifiers come from each mouse event as well as from key events, so
Ctrl works when a field has focus. Alt+right-drag changes the diameter by twice
the horizontal drag in layer pixels, so the ring's edge follows the pointer.

## Dialog height

The new controls would raise the dialog's minimum height past 1,000 px. The
option groups go in a scroll area; OK, Cancel, the mesh buttons and Advanced Mode
stay fixed above it.
