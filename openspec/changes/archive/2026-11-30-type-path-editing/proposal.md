# Proposal: Edit a type layer's path

## Why

A type layer's own path cannot be edited after commit (#1684). CS6 lists the
selected path-type layer's path in the Paths panel as `<layer> Type Path`, and
Path Selection and Direct Selection edit it: anchors, handles, the whole path,
and, for type on a path, the start and end markers, where dragging a marker
across the path flips the type to the other side. #1519 shipped Dynamic Text,
whose size should refit when its path is edited.

## What changes

- The Paths panel lists `<layer> Type Path` for the selected on-path or area
  type layer. Path Selection and Direct Selection edit that path on the canvas
  as they edit a shape layer's outline.
- Anchor, handle, and whole-path drags re-lay the type along the edited path
  (area type reflows inside it). Each drag records one history state under the
  tool's existing label; undo restores the layer.
- A type path stays one component with at least two anchors, and area type's
  path stays closed. Edits that would break that are refused.
- On-path type gains an end marker beside its start marker. Both show while
  Path or Direct Selection targets the path and drag along it. The text runs
  from the start marker to the end marker and overflows past the end.
  Dragging a marker across the path flips the type: it moves to the other side
  and reads the other way, and the markers swap roles.
- Dynamic Text refits its size on every path edit. Editing a Circle, Arch, or
  Bow path turns its shape into On Path. Flipping dynamic type toggles Reverse
  Direction. The fit measures the length between the markers.
- PSD: the end marker is written as the second `TextRange` value and the flip
  as path-data key `7`; both are read back.

## Capabilities

- Added: `tools/type-path-editing`.
- Modified: `tools/dynamic-text` (the fitted length runs from the start
  marker to the end marker).

## Impact

- `pictura-core`: `TextPath::end` and `TextPath::flip`.
- `pictura-codec`: write and read the end fraction and the flip.
- `pictura-render`: layout honours `end` and `flip`; `fit_dynamic` measures
  between the markers; `edit_type_path`, `type_path_markers`, and
  `move_type_path_marker` for the bridge.
- `pictura-app` bridge: `layer_target` resolves a selected path-type layer;
  `edit_target_with` re-sets the type layer; marker queries and a marker drag.
- `pictura-app` C++: the Paths panel Type Path row; Path and Direct Selection
  marker hit, drag, and overlay; new `tst_type_path_edit`.

## Out of scope

- Path operations, Free Transform Path, and the Pen and shape tools on a type
  path: they add components or depend on #542; the type layer's own Free
  Transform is unchanged.
- Photoshop's exact marker hit area, cursors, and history label for a marker
  drag: no CS6 oracle; approximated, see design.
- `FrameMatrix` and a non-identity frame transform on import (unchanged
  `ponytail`).
