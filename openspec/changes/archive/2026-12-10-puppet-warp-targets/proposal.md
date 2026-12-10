## Why

#1660 shipped interactive Puppet Warp for bounded 8-bit raster layers and raster
user masks, but left native-depth rasters, vector masks, and Smart Objects
outside the change (#1792). Users who edit 16/32-bit documents, vector-masked
layers, or placed Smart Objects cannot use the tool.

## What Changes

- Puppet Warp targets retained native 16- and 32-bit RGB/Grayscale rasters and
  commits the warped samples back at the document depth without clamping
  32-bit float values.
- Puppet Warp targets the active vector mask and deforms its subpath points
  through the same mesh, keeping the mask vector.
- Puppet Warp targets an embedded Smart Object and commits as a
  non-destructive Smart Filter, so the embedded source stays editable.
- The options bar, mesh overlay, preview, stale-target checks, and one-undo
  transaction semantics carry over to every new target kind.
- Action replay is deferred: the interactive session still owns pins and the
  script command continues to open the session rather than replay a parameter
  set.

## Capabilities

### Modified Capabilities

- `tools/puppet-warp`: supported targets, native-depth sampling, vector-mask
  path deformation, and Smart Object Smart Filter publication.

## Impact

`crates/pictura-ops` (depth-generic mesh raster and forward mapping),
`crates/pictura-codec` (Puppet Warp Smart Filter options),
`crates/pictura-render` (Smart Filter decode/apply), and
`crates/pictura-app` (target binding, preview, commit, vector-path write-back,
and Qt tests).
