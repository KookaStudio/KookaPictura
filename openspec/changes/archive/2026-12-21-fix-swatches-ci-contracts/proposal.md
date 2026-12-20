## Why

Swatch color application treats the raster pixel lock imposed on live Type as a lock on editing its color. The CI fixtures also need to identify the library grid and carry group metadata when restoring a grouped snapshot.

## What changes

- Allow swatch color edits to live Type and Shape content with intrinsic raster locks.
- Honor Lock All and keep existing layer opacity.
- Exercise the library grid and complete group snapshot in the affected Qt regressions.
