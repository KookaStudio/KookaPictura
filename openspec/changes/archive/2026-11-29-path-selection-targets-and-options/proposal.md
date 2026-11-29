## Why

A Work Path or saved Paths row can continue intercepting canvas clicks after a user switches layers. Path Selection also lacks the controls needed to choose its search scope and edit the selected shape without switching tools.

## What Changes

- Honor explicit Paths rows until an explicit Layers action changes the layer anchor; preserve their routing through history restoration. Pick eligible layer outlines in the selected scope and respect stacking order.
- Reuse shape appearance and linked dimensions on the focused editable shape. Add component alignment and distribution, a path display menu, edge snapping and a constrained Direct Selection segment drag.
- Keep Merge Shape Components and the contextual transform commands available on the focused path under their existing contracts, including safe cancellation before retargeting.

## Capabilities

### Modified Capabilities

- `tools/path-selection-tool` gains canvas routing and Options-bar controls.

## Impact

Path tools, shape appearance controls, layer selection, path overlay rendering and Qt tests. The reference combines CS6 operations and more recent toolbar controls. It guides functionality without defining the visual design or claiming complete CS6 parity.
