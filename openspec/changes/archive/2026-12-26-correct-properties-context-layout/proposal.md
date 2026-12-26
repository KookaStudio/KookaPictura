## Why

Properties now uses compact rows from the supplied reference. The previous section layout requirement and UI scale assertions still describe the earlier wide layout. Background selection also leaves Dynamic Text bound to a previous type layer.

## What Changes

Specify the compact transform, alignment and document layout. Keep the existing Dynamic Text visibility requirement when leaving type editing.

## Capabilities

### Modified Capabilities

- `ui/properties-panel-pixel-layer` aligns the section layout with the compact dock.

## Impact

Properties context changes and offscreen Qt coverage. No new dependencies.
