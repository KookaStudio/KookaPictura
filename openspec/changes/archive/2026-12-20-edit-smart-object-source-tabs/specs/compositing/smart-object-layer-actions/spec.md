## MODIFIED Requirements

### Requirement: Edit Contents eligibility and refusal

The application SHALL enable Edit Contents for a non-group, non-adjustment
layer with an embedded PSD/PSB source that parses or a supported embedded PDF
or PDF-compatible AI source, or for a supported direct linked source under `interop/linked-smart-object-refresh`. A read-only eligibility check SHALL reject every
other target and SHALL NOT mutate the document. A refused dispatch SHALL
record no history state.

#### Scenario: A PSD/PSB source is editable

- **WHEN** `layer_can_edit_smart_object_contents` is called on a non-group, non-adjustment layer whose `Embedded` smart object has a payload that parses as a PSD/PSB document
- **THEN** it returns `true`

#### Scenario: A non-parsing source is refused

- **WHEN** the target layer carries a non-empty payload of an unsupported format such as a placed JPEG
- **THEN** the predicate returns `false` and the command is disabled

#### Scenario: A non-embedded object is refused

- **WHEN** the target is an external link outside the supported local formats, an alias, or an unresolved record
- **THEN** the predicate returns `false` and the command is disabled

#### Scenario: A non-smart layer is refused

- **WHEN** the target layer has no smart object
- **THEN** the predicate returns `false`

#### Scenario: A group or adjustment layer is refused

- **WHEN** the target path resolves to a group or a layer with adjustment data
- **THEN** the predicate returns `false`

#### Scenario: An empty payload is refused

- **WHEN** the target layer's smart object has no payload or an empty payload
- **THEN** the predicate returns `false`

#### Scenario: An unresolved path is refused

- **WHEN** `path` does not resolve to a layer
- **THEN** the predicate returns `false`

#### Scenario: The predicate mutates nothing

- **WHEN** the predicate is called on any target and the document is compared with a pre-call clone
- **THEN** the two documents are equal

### Requirement: Saving an editor commits the source and records exactly one Edit Contents undo state

The bridge SHALL expose `commit_smart_object_edit(layer_path, file_path) ->
bool`. It SHALL apply the same engine operation as
`replace_smart_object_contents` (read `file_path`, decode it as a PSD/PSB
source, swap the origin layer's embedded source, clear its pixel proxy, and drop
the preserved config block and matching linked-source record) and, on success
only, SHALL clear the link sets, recomposite, and record exactly one history
state labelled `"Edit Contents"`. The existing
`replace_smart_object_contents` method SHALL keep its signature, behavior, and
`"Replace Contents"` label. Saving an editor tab SHALL be intercepted in the
application's Save path. It SHALL write the private PSB using the native save
worker, then stage the source update on the cancellable document worker. The
update SHALL land only on the same origin document and Smart Object and SHALL
write no user-chosen file or open a Save dialog. The editor tab SHALL remain
open and SHALL be marked clean after the origin update succeeds and the editor
still has the saved revision. A failed or cancelled origin update SHALL leave
the editor's edits pending and the parent unchanged.

#### Scenario: Save commits and records one state

- **WHEN** an editor tab is saved after the document was edited
- **THEN** the origin layer's embedded payload is the edited source and exactly one history state labelled `"Edit Contents"` is added

#### Scenario: The origin recomposites to the edited source

- **WHEN** the committed origin is composited
- **THEN** the original layer paints the edited source scaled into its existing rect

#### Scenario: The editor stays open and clean

- **WHEN** saving an editor commits successfully
- **THEN** the editor tab stays open and reports no unsaved changes

#### Scenario: Save writes no user file and shows no dialog

- **WHEN** Save runs on a session editor
- **THEN** no Save dialog is shown, no user-chosen file is written, and the only file written is the session temporary file

#### Scenario: Refusal records nothing

- **WHEN** the edited document cannot be serialized or the commit is refused
- **THEN** the bridge returns `false`, the origin is unchanged, and its history count is unchanged

#### Scenario: Cancelling the parent update leaves the editor dirty [embedded_editor_cancel_update]

- **WHEN** the private PSB is written and updating the origin is cancelled
- **THEN** the parent is unchanged, the editor stays open with unsaved edits, and a later Save can retry

#### Scenario: Parent commands use validated source facts after an edit [embedded_editor_hot_path]

- **WHEN** a layered PSB is saved to a Smart Object and the temporary editor is then closed
- **THEN** the parent shows the changed source and repeated command availability checks SHALL reuse the installed source's validated geometry and visible-frame count without decoding or scaling the source again

#### Scenario: Source facts follow a shared payload revision [embedded_availability_revision]

- **WHEN** eligibility is checked repeatedly after a payload is shared, replaced, or made invalid
- **THEN** the bounded facts cache SHALL reuse unchanged shared results and resolve the changed source independently, including refusal of invalid sources

#### Scenario: An oversized source can cache its placed pixels [embedded_editor_oversize_source]

- **WHEN** a saved PSB's native raster exceeds the renderer cache budget but the Smart Object's exact placed raster fits
- **THEN** the worker SHALL cache the exact placed raster for the current placement dimensions so the compositor can reuse it without decoding the PSB during publication

#### Scenario: Replace Contents still records its own label

- **WHEN** `replace_smart_object_contents` runs on a replaceable layer
- **THEN** it records exactly one `"Replace Contents"` state, unchanged from before

### Requirement: Discarding or closing an Edit Contents session leaves the origin unchanged

Closing an editor tab without saving SHALL leave the origin document unchanged
and SHALL record no history state. Closing an editor SHALL remove its session and
delete its temporary file. Closing the origin SHALL remove every session
targeting it and SHALL leave each orphaned editor open as an ordinary untitled
document; a later Save on an orphaned editor SHALL behave like Save As for an
untitled document and SHALL NOT write the deleted temporary file. Destroying the
window SHALL delete every session's temporary file.

#### Scenario: Closing the editor unsaved leaves the origin unchanged

- **WHEN** an editor tab is closed without saving
- **THEN** the origin document is unchanged and its history count is unchanged

#### Scenario: Closing the editor removes the session and its temp file

- **WHEN** an editor tab is closed
- **THEN** the session temporary file no longer exists and the session is dropped

#### Scenario: Closing a dirty editor honors Save and Discard [embedded_editor_close_save]

- **WHEN** the user closes a dirty editor tab
- **THEN** Save applies one origin history edit before closing, Discard leaves the origin unchanged, and either completed close deletes the temporary PSB

#### Scenario: Closing the origin orphans the editor as untitled [embedded_editor_parent_close]

- **WHEN** the origin document is closed while an editor for it is open
- **THEN** the editor tab stays open with an empty document path and no session

#### Scenario: An orphaned editor does not write the deleted temp file

- **WHEN** Save runs on an orphaned editor
- **THEN** it routes through Save As and no file is written to the deleted temporary path

#### Scenario: Window destruction cleans up temp files

- **WHEN** the main window is destroyed with live sessions
- **THEN** every session's temporary file is deleted

## REMOVED Requirements

### Requirement: The Edit Contents command opens the source as a new untitled editor document

The named temporary PSB editor supersedes the untitled source tab.

## ADDED Requirements

### Requirement: Prepare edited Smart Filters on the document worker

A saved embedded revision SHALL prepare its active supported Smart Filter chain using the parent composite cache when its working rectangle fits the source budget. Preparation SHALL preserve the editable filters and mask.

#### Scenario: Parent reuses the saved Camera Raw result [smart_contents_filtered]

- **WHEN** a PSB with Camera Raw on its parent layer is saved and the parent is rendered and its opacity changed
- **THEN** the clipped filtered pixels are prepared once and reused while resident

#### Scenario: Oversized chain remains lazy [smart_contents_budget]

- **WHEN** the filtered working rectangle exceeds the source cache budget
- **THEN** save succeeds without speculative filter evaluation

### Requirement: The Edit Contents command opens the source as a named temporary PSB editor

The application SHALL expose `Layer > Smart Objects > Edit Contents` with the
stable id `LayerSmartObjectEditContents` (`"layer.smartObject.editContents"`).
The command SHALL be enabled according to Edit Contents eligibility. When
dispatched on an editable PSD/PSB source it SHALL write a native version-2 PSB
in a private per-editor temporary directory, open that file as an ordinary
document with its decoded source layers and composite, and open the editor clean
in a tab named for the layer's sanitized basename and `.psb` suffix. The
temporary path SHALL stay outside the recent-files list.

#### Scenario: The command is registered with its stable id

- **WHEN** the command registry is built
- **THEN** `LayerSmartObjectEditContents` is registered as an implemented `Layer > Smart Objects > Edit Contents` command

#### Scenario: Enabled only for an editable source

- **WHEN** the current layer is an editable smart object
- **THEN** the command is enabled, and it is disabled when the current layer is a non-smart layer, a group, an adjustment layer, an unsupported link, or an embedded object with an empty or unsupported payload

#### Scenario: One new named PSB editor tab opens

- **WHEN** the command runs on an editable PSD/PSB smart-object layer
- **THEN** exactly one clean tab is added, its title matches the on-disk temporary PSB filename, and it holds the decoded source content

#### Scenario: Opening records no state on the origin

- **WHEN** the command opens an internal PSD/PSB editor
- **THEN** the origin document is unchanged and its history count is unchanged

#### Scenario: An ineligible target adds no tab

- **WHEN** the command is dispatched while the current layer is not editable
- **THEN** no tab is added, no history state is recorded, and no origin state changes
