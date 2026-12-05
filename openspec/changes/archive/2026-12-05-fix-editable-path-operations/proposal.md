## Why

Boolean drawing currently replaces the original outlines. A cutout cannot be moved or changed independently, and an empty result leaves the previous fill visible. Photoshop CS6 stores editable components until the user explicitly merges them.

## What Changes

- Shape, Pen, and Freeform Pen drawing attach a path operation to the incoming component on the appropriate target.
- Path Selection changes the operation of selected components and preserves their operations when arranging or moving them.
- Rendering and path-to-selection use the ordered operations. PSD save and reopen retain editable components.
- Merge Shape Components still explicitly resolves the selected path into an editable outline.

## Capabilities

### Modified Capabilities

- `tools/shape-path-operations` defines editable operands, operation order, drawing targets, and explicit Merge Shape Components.

## Impact

Affects the toolbar, path editing, mask coverage, path-to-selection, and path records. Unannotated paths continue to use their existing shared fill rule.
