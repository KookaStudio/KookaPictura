# Design

## 1. Bare tile columns (`composite_columns.rs`)

`composite_banded_with_plan` already copies a band whose first composited root
is opaque and alone. When it is not alone, `composite_bare_columns` cuts the
band at the document's tile columns and asks each layer shown above the base
whether its alpha plane is uniformly 0 there (`Plane::uniform_over`, a read of
the tile states, never a scan). In those columns the base's colour is copied
at alpha 255; every other run of columns is composited from the same first
root as its own canvas region. This is exact because every blend kernel skips
a sample of content alpha `<= 0`, and the path accepts only plain pixel layers
(no effects, clipping, groups, knockout, or native sources) in 8-bit RGB.

## 2. Solid blocks of a reduced level (`region_level.rs`, `tile_build.rs`)

`region_level_solid` takes an optional `Level0Solid` probe besides the level-0
source. Each chunk of rows is cut into blocks of whole tile columns, at least
`2^level` wide, so every cut is a multiple of `2^level`. A block the probe
answers is filled with its value premultiplied: every level-`level` pixel over
it averages level-0 pixels of that block alone, and the rounded mean of equal
values is that value. Other blocks go through the usual read, premultiply and
halvings. `build_keys_solid` threads the probe through strips and folds;
`build_keys` passes none.

`CompositeSolid` (render) answers for layers: the band's first shown root, a
plain opaque base whose colour planes are uniform over the block, under shown
roots that are all transparent there. The app's `DisplaySolid` picks the same
source `display_region` reads (the stored composite's uniform tiles, or the
layers) and converts the one pixel to the display as `display_region` does.
The merged-preview, mask, and HDR sources pass no probe.

## 3. Measurement

`jump_back_across_strokes_profile` prints the tile job's phases
(`tile_job_phases`). Same aarch64 host, memory-capped, three runs each:
bare columns alone 676–793 ms, with the solid blocks 203–238 ms (issue
baseline 2615 ms).
