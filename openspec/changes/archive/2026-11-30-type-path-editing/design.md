# Design: Edit a type layer's path

## Model

`TextPath` gains two fields:

- `end: Option<f64>`: the end marker, an arc length along the travelled path
  like `start`. `None` is the path's end (for a closed path, one loop after
  `start`), so every existing layer and every reader that leaves it unset keeps
  today's layout.
- `flip: bool`: the text travels the subpath reversed, which puts the glyphs
  on the other side of the path and reverses the reading direction.

`start` and `end` stay measured along the path in the direction the text
travels. Flipping a layer therefore remaps its markers to
`start' = total − end` and `end' = total − start`, so both stay at the same
canvas points and swap roles. Dynamic Text already travels reversed for
Reverse Direction. A flip of dynamic type toggles `DynamicText::reverse` and
leaves `flip` unset, so the Properties checkbox and the drag agree. Plain
type toggles `flip`. `travel` reverses when exactly one of the two is set.

## Layout and fit

`layout_path` limits the text at `end` (clamped to `[start, total]` on an open
path, `start + total` at most on a closed one) and reports overflow past it.
The overflow marker sits at the end marker. `fit_dynamic` fits to
`end − start`.

## Editing

`pictura_render::edit_type_path(spec, subpaths) -> Option<TypeSpec>`:

- refuses anything but one subpath with at least two anchors, and refuses an
  open subpath for area type;
- keeps `start` and `end` in range of the new length, and drops `end` when it
  was at the old end (the end marker stays at the path end);
- turns a Circle, Arch, or Bow shape into `DynamicShape::Path`;
- returns the re-set spec; `replace_type_layer` refits and re-renders.

The bridge's `layer_target` resolves the selected layer when it is path type
(`TextPath` present), under the same `path_on_layer` switch Path and Direct
Selection turn on for shape layers. `path()` reads the type path as a one-
component `VectorPath`. `edit_target_with` passes the edited subpaths through
`edit_type_path`. A refused edit leaves the layer alone, and the tool sees
nothing change. Like a shape drag, a step re-sets the layer and defers the
composite to the release, which records one state under the tool's label
(`Edit::Meta` after the flushed damage, as for shapes).

The Pen turns the layer target off and keeps drawing on the Work Path. The
shape tools act only on shape layers (`is_shape_layer`), and an edit that
would add a component is refused by `edit_type_path` anyway. Path operations
(`path_replace_target_outline`) and Free Transform Path refuse a Type Path
target (`ponytail:` #542). The Paths panel shows the target as the shape row
does, labelled `<layer> Type Path`; Duplicate, Delete, Rename, and Save are
not offered on it, and Make Selection, Fill, and Stroke work on it as on the
shape row. A gesture backs up the whole type layer (`PathRestore::TypeLayer`),
so an aborted drag restores its text and pixels.

## Markers

`type_path_markers(spec)` returns the start and end marker points and their
path normals (in document pixels, in travel order). The overlay draws each
marker as a short tick across the path through that point (the end tick
marked with a small circle), as CS6's I-beam-and-dot markers.
`move_type_path_marker(spec, which, point)` projects `point` to the nearest
arc on the travelled path. When `point` lies more than a few pixels from the
path on the side opposite the glyphs, the drag flips the layer first. It keeps
`start ≤ end` on an open path by clamping. One drag re-sets the layer per step
and records one "Edit Type Layer" state on release (CS6's own label for this
is unverified).

Press priority with Direct Selection: an anchor or handle of the selected
component, then a marker, then a segment. With Path Selection: a marker, then
the path. The marker grab radius is the tools' eight screen pixels.

## PSD

`TextRange` (path data key `6`) is `[start, end]` as fractions of the
travelled length: today's writer puts `1.0` in the second slot, which is the
`None` end. Path data key `7` is the flip (today always `false`). The reader
maps the second value below 1 to `end` and `7` to `flip` (to `reverse` when
`picturaDynamicText` is present). Photoshop CC's flipped-type rendering is not
re-checked here; the round trip is tested against Pictura's own writer.

## Ceilings

- `ponytail:` the marker drag re-lays the text per pointer step; very long
  text may lag. The composite is already deferred to the release.
- Marker hit area, flip threshold, and the marker drag's history label are
  approximations.
