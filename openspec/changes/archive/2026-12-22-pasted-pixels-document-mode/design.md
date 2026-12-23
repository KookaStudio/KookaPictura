## Context

`paste_clip` built a transparent RGB layer with `transparent_layer` and copied
the clip's packed RGBA into it by channel id, without reading `doc.mode`.
`raster_layer_from_rgba(mode, …)` (#1957) already maps packed RGBA to the
planes of a working mode.

## Decisions

- `paste_clip` builds its layer with `raster_layer_from_rgba(doc.mode, …)`
  from the clip's masked RGBA, then sets the paste position and the Paste
  Into / Outside mask as before. One mapping serves Place and Paste, so the
  two cannot drift.
- A Grayscale copy replicates its gray plane into R, G, and B, and the luma of
  a neutral pixel is that pixel's value, so copying and pasting inside a
  Grayscale document keeps its values.
- Vanishing Point paste and Layer via Copy are out of scope: the first writes
  through its own editor float, and the second copies a layer that already has
  the document's planes.
