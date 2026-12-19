## Design

### Single-glyph icon columns

`ActionsTreeModel` keeps its three-column shape and standard
`CheckStateRole`/`ActionIncludedStateRole`/`ActionModalStateRole` data for
accessibility and tests. `ActionsTreeDelegate::initStyleOption` clears
`QStyleOptionViewItem::HasCheckIndicator` so Qt does not draw a native checkbox
beside the custom check-mark or modal-box decoration. `ActionsTreeView` handles
left clicks on columns 0 and 1 itself, emitting the existing inclusion/modal
toggle requests when the cell is checkable.

### Command-bus recording fallback

`CommandRegistry::dispatch` records a recordable catalogue command (classified
by the new Rust `command_is_recordable` bridge) when no recording sink call
happened during its handler and no modal dialog it opened was rejected.
Explicit `recordCommand` calls still win and suppress the fallback; nested
dispatch is tracked with a depth counter. Commands whose recording happens
asynchronously (Open/Save/Place, Free Transform, Puppet Warp, transform sessions)
are excluded from the fallback.

`LayersPanel` reports New Layer/Group dialog values and panel operations
explicitly, so those steps carry parameters and also record from panel buttons
that bypass the command bus. Executors in `menu_layer_ops.cpp` replay the new
layer/group and layer structure commands.

### Crop recording and replay

`ToolServices` gains `recordActionCommand`; `ToolController` forwards it as
`actionCommandRecorded` to the frame's command registry. `CropToolHandler`
reports an `image.crop` step with rectangle, delete-pixels, fill, history label,
and optional straighten/resample values after a successful commit. The
`image.crop` executor replays the same engine call (`crop_to`,
`straighten_crop`, or their resampled variants), and the Image > Crop selection
path records and replays the legacy rectangle crop.

### Tool recording default

`Allow Tool Recording` defaults on in `SessionState`, the Actions panel, and the
Rust engine. `actionsToolRecordingRevision` (additive session key) migrates a
session that saved the old off default to on once; later explicit off choices
persist. The Actions panel still exposes the menu toggle to turn it off.

### Multi-window bridge restoration

`ActionsEngineBridge` remembers the previously active bridge and restores it on
destruction, keeping tool-stroke recording hooks valid after a secondary window
closes.
