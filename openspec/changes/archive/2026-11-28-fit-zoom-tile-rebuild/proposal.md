# Proposal: fit-zoom tile rebuild (#1610)

## Why

Jumping back 12 history states on a 21000² RGB document painted with 15 large
brush strokes takes 26 ms, but the 36 fit-zoom tiles (level 4) then take
2615 ms to rebuild on a worker. The empty layer the strokes sit on spans the
whole canvas, so every band of every tile went through the `f32` canvas, and
every level-0 pixel was composited, premultiplied and halved four times,
although almost all of the canvas is the white Background alone.

## What changes

- A band whose stack is an opaque plain base under plain 8-bit RGB layers
  copies the base's colour in the tile columns where every shown layer above
  it is transparent (alpha tiles uniformly 0), and composites only the other
  columns.
- A reduced tile asks, for each block of whole tile columns, whether the
  display source would give every pixel of it one value, read from tile
  states alone (the stored composite's uniform tiles, or a uniform base under
  transparent layers). Such a block is filled with that value, never
  composited, premultiplied or halved.
- The opaque-base test reads a uniform alpha tile's value instead of scanning
  it.

No pixel changes: every tile stays byte-identical to the direct level-0 build
(`compositing/tile-pyramid`). On an aarch64 laptop the fit-zoom tile job of the
profile drops from about 1640 ms to 680–790 ms with the bare columns and to
200–240 ms with the solid blocks.

## Capabilities

- New: `compositing/uniform-tile-shortcuts`.
