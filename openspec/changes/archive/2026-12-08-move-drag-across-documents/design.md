# Design

## Context

- `tool_move.cpp` hands a press without a selection to a layer `QDrag` when
  `FileDropRouter::otherDocumentTabAt` finds another tab. The selection-outline
  drag already uses `otherDocumentAt`, which also finds another document's
  canvas, including tiled panes and floating windows (each canvas has the drop
  router installed, `frame_canvas.cpp`).
- `routeLayerDrag` copies into `frame_->activeView()`. Over a canvas that is
  the active document, not the canvas's, so a tiled drop on a background pane
  copies into the wrong document.
- `copy_path_to_document` (`transfer.rs`) deep-copies one node and refuses
  another mode or depth. `Image > Mode` already converts whole documents:
  `convert_mode_with_profiles`, `convert_bit_depth`, and the 32-bit tone map
  `convert_depth_exposure_gamma`.
- A selected-pixels Move drag runs in `ToolController` (`contentMove_`); the
  hand-off check there excludes it.

## Decisions

### D1 Conversion through a scratch document

The copied nodes are cloned into a scratch document that is `src` with its
layer tree replaced by those nodes at the root (source order kept) and its
document-level extras (alpha channels, variables, retained composite store)
cleared. The scratch converts with the same functions `Image > Mode` uses, so a
copied layer converts exactly as it would in place. Order:

1. A 32-bit source with a lower target depth tone-maps first
   (Exposure & Gamma, exposure 0, gamma 1). That conversion flattens, so the
   copies merge into one layer (`ponytail:` CS6 keeps them separate).
2. Mode: a Bitmap source goes through Grayscale; a pair the IMG-004 matrix does
   not join directly goes through RGB.
3. Depth: the remaining 8/16/32 change by `convert_bit_depth`.

The destination's working CMYK profile and conversion options are passed, as
the `Image > Mode` bridge does. Equal mode and depth skips the scratch.

Bitmap, Indexed, Duotone, and Multichannel destinations hold no ordinary layer
stack, so a different-mode drop there is refused (unchanged), with a status
message.

### D2 Placement after insertion

Insertion stays as today. Then every created node is translated by one offset:

- `Keep`: none (Layers-panel drags, unchanged).
- `Offset(dx, dy)`: the pointer drop. `dx, dy` is the destination image point
  under the release minus the source image point where the drag was pressed,
  so the content keeps its grab offset.
- `Centre`: the union of the copies' content bounds is centred on the
  destination canvas (a tab drop, or Shift with different pixel sizes).
- `CentreUnlessSameSize`: Shift; same pixel size keeps the position.

The translation walks each copied subtree and shifts every node with the
existing `offset_layer` (rect, store, mask, type anchor); a shape layer moves its
outline with `map_shape_layer`. Locks do not stop it, since the copy is new.

### D3 Hand-off and payload

`tool_move.cpp` uses `otherDocumentAt` (tabs and canvases). The Move-tool drag
adds `application/x-pictura-move-grab` (the press point in source image
coordinates) to the layer payload; the router reads it to choose `Offset` /
`Centre` / Shift, and a payload without it keeps `Keep`.

A selected-pixels drag carries `application/x-pictura-move-pixels` (source view
and grab point). On drop the router calls `copy_selection_from_document`,
which reads the source's active layer and live selection at drop time; the
blocking drag runs after the content move has been cancelled, so the source
selection and pixels are back in place.

`routeLayerDrag` picks the target with `dragTarget` (the canvas's document, or
the hovered tab's) and activates it before copying.

### D4 Selected pixels into a layer

The source layer is cloned and cropped to the selection bounds with
`shrink_layer_to`, which crops every channel and the native-depth or
source-mode store (a CMYK layer keeps its ink planes, a 16-bit layer its
precision). The selection coverage and the layer mask are folded into its
transparency (working alpha and any native alpha plane), and it is rebuilt as a
plain layer, trimmed to its content, then follows D1 and D2. Its name is the
destination's next `Layer N`. `ponytail:` a vector mask is not folded in.

## Risks

- A scratch clone shares tiles, so it is cheap, but a conversion composites the
  scratch at canvas size. The same cost as `Image > Mode` on that document.
