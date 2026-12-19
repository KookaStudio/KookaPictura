## Design

`edit_fill` in `paint_tools/fills/imp.rs` now shares an implementation with
`edit_fill_whole_layer`. The whole-layer variant runs the same paint/mode/
opacity/alpha pipeline but substitutes the document canvas rectangle for the
target bounds and passes no selection coverage to `bucket::fill_within`.

The Vignette action's Fill step carries `wholeLayer: true`; the C++ `edit.fill`
executor selects `edit_fill_whole_layer` when that flag is present. The Actions
tree model omits the internal `wholeLayer` key when building the visible
parameter rows, so the displayed rows remain `Using: white`, `Opacity: 100%`,
and `Mode: normal`.

The Fill step does not deselect: after the action, the selection remains
available until the user deselects, while the white backdrop already spans the
canvas and the copied layer fades into it through the feathered alpha.

The persisted-palette migration revision advances to 2. Revision 2 updates an
existing Vignette (selection) Fill step that lacks `wholeLayer` without
re-inserting a Vignette action the user deleted after revision 1.
