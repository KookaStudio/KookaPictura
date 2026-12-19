## Design

### Action steps and replay

`Frame Channel - 50 pixel` is compiled into `ActionLibrary::default_set()` after
`Vignette (selection)`. Its steps are app-native command steps (except the
inserted Stop step), all with dialog replay off. The commands are:

- `panel.history.newSnapshot`, `image.mode.rgb.color`, `panel.swatches.reset`,
  `select.set`, `select.duplicateSelection`, `image.canvas.size`,
  `panel.channels.select`, `panel.channels.duplicate`,
  `edit.transform.translate`, `panel.channels.new`, `select.addChannel`,
  `select.subtractChannel`, and `edit.fill`.

A picture view carries an action-only active channel target (`None` for the
composite/layer). Selecting a named alpha channel, duplicating it, or creating a
new channel updates that target; selecting RGB clears it. `edit.fill` and
`edit.transform.translate` branch to the active channel when it is set and to
the active layer otherwise. Channel operations record normal document history
states and refresh the Channels panel through the existing `changed` signal.

`image.canvas.size` replay accepts percent width/height plus horizontal/vertical
anchors in addition to the recorded pixel width/height/anchor form, so the
action's 200% centered canvas size needs no dialog. `image.mode.rgb.color`
treats an already-RGB document as a successful no-op instead of failing the
action.

### Tree labels

The Actions tree parameter helpers move to `actions_tree_params.{h,cpp}` so the
new command labels fit without exceeding the tree model's size cap. The labels
match the Photoshop action tree: `To: RGB color mode`, `Width: 200%`,
`Position: 50 pixels, 50 pixels`, `With Relative`, `Name: “…”`,
`Color Indicates: masked areas`, `Add/Subtract channel …`, and Stop's
`Message: “…”` / `With Continue` children.

### Palette upgrade

The compiled-in default-actions revision advances to 4. Revision 4 inserts a
missing `Frame Channel - 50 pixel` in default order (after Vignette and before
Duplicate Layer) once; existing actions and order stay intact, and a
deliberately deleted action is not re-added after revision 4 is recorded.
