## Why

Puppet Warp opens a separate editor, so the user cannot position pins against the live document and its other layers. Move Puppet Warp into the workspace for #527.

## What Changes

- Edit > Puppet Warp begins a pending transform on the current document canvas.
- The options bar provides Mode, Density, Expansion, Show Mesh, Pin Depth, Rotate and angle, Reset, Cancel, and Apply using Pictura controls.
- Existing mesh and pin gestures work in document coordinates through viewport navigation. Preview, commit, and history share the existing solver and raster replacement.

## Capabilities

### Modified Capabilities

- `tools/puppet-warp`: workspace session, document-integrated preview, input ownership, and lifecycle.

## Impact

Tool controller, image view, options bar, transform bridge, and Qt regression tests.
