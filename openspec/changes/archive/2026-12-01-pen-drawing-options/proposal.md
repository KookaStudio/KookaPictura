## Why

Pen and Freeform Pen offer three drawing modes, but their Options bars lack the appearance and target controls already available in Pictura's Shape and Path Selection tools.

## What Changes

- Reuse the fill and stroke controls in Shape mode and apply the chosen appearance when the shape layer is published. Offer linked dimensions for an existing editable shape.
- Expose straight-edge snapping for Pen-created shapes and retain Pen and Magnetic Pen gesture options.
- Provide access to Merge Shape Components and component alignment and distribution through Path Selection, which owns component selection. Preserve the existing Path and Pixels landing behavior and Pen anchor history; publish Shape output atomically.

## Capabilities

### Modified Capabilities

- `tools/pen-tool` covers the shared Pen and Freeform Pen drawing Options bars, including mode and target admission.

## Impact

Pen and Freeform Pen Options bars and landing, shared shape controls, path edit command routing and Qt regression tests.
