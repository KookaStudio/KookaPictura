## Design

### Default action structure

`ActionLibrary::default_set()` builds `Vignette (selection)` first, with the
remaining four existing defaults after it. The action uses the next free button
color (blue) so every default action keeps a distinct color.

The seven steps are `ActionStep::command` values with dialog replay off and
these command ids and parameters:

| Step | Display name | Command id | Parameters |
|---|---|---|---|
| 1 | Make snapshot | `panel.history.newSnapshot` | `from: currentHistoryState`, `using: fullDocument` |
| 2 | Feather | `select.modify.feather` | `radius: 5` |
| 3 | Layer Via Copy | `layer.new.layerViaCopy` | none |
| 4 | Show current layer | `layer.show.layers` | `toggleOthers: true` |
| 5 | Make layer | `layer.new.layer` | none |
| 6 | Fill | `edit.fill` | `contents: white`, `opacity: 100`, `mode: normal` |
| 7 | Move current layer | `layer.arrange.backward` | `to: previousLayer` |

`layer.show.layers` is a new app-native command definition (not a menu entry):
it mirrors the existing `layer.hide.layers` command id and is only needed for
action playback. Its `toggleOthers` parameter runs the existing solo visibility
operation, which snapshots visibility and shows only the current layer and its
ancestors as one undo step.

### Replay executors

The executors live beside each command's existing handler so the normal UI and
action replay stay on one bridge path:

- `panel.history.newSnapshot` creates the next auto-numbered history snapshot
  without the label dialog.
- `select.modify.feather` applies the recorded radius through
  `modify_selection("feather", radius)`.
- `layer.new.layerViaCopy` mirrors Ctrl+J: selection copy on a raster target,
  otherwise layer/group duplication.
- `layer.show.layers` with `toggleOthers` calls `solo_set` on the current
  layer; without it, shows the current layer.
- `layer.new.layer` creates a default empty layer above the current anchor
  without opening the New Layer dialog.
- `edit.fill` resolves `contents` values (`white`, `black`, `gray`,
  `foreground`, `background`, or the recorded ARGB `color`) before calling the
  fill engine.
- `layer.arrange.backward` runs the existing one-step-back arrange operation.

Every executor returns a named refusal when its preconditions are missing so
playback stops on the first failing step. In particular, Feather without a
selection refuses and leaves the layer stack unchanged.

### Parameter labels

The action tree keeps raw machine parameter keys in the engine snapshot. The
C++ tree model maps the known Vignette command parameters to human labels when
building param rows (`Radius: 5 pixels`, `Using: white`, `Opacity: 100%`, and
so on); unknown commands and parameters keep the existing `key: value` form.

### Provenance

The action is authored from the user-provided behavior reference and the
project's own command model. No Adobe preset bytes or code are copied.
