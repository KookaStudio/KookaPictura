## Why

Selecting overlapping shape layers shows both outlines, but shape-area operations act on components in one path. Photoshop CS6 provides a separate editable Merge Shapes command for combining the layer outlines first. The existing raster merge cannot fill that role.

## What Changes

- Select two or more compatible shape layers and invoke Merge Shapes from the existing Layer, Layers, or Ctrl+E command.
- Keep the paths editable in the upper shape layer. The Path Selection tool can then pick one component and apply an operation.
- Keep incompatible all-shape selections disabled and retain the current raster merge for mixed or raster selections.

## Capabilities

### Modified Capabilities

- `compositing/layer-management` adds context-sensitive editable shape-layer merging.

## Impact

Affects the Layer and Layers panel merge commands, shape vector-mask state, and document undo.
