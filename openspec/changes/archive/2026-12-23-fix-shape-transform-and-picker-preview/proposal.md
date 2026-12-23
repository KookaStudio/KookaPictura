## Why

After a shape layer is scaled with Free Transform, its editing outline and anchors appear at the committed coordinates until Apply. The Custom Shape picker can grow its embedded panel past the popup window's edges.

## What Changes

- Draw the shape outline, anchors, and visible direction handles with the pending layer transform.
- Resize the Custom Shape picker popup along with its panel when the grip is dragged.

## Capabilities

- `tools/shape-layer-transform`
- `tools/custom-shape-libraries`
