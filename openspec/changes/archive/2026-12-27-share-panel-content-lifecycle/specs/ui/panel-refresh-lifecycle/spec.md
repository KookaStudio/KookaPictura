## ADDED Requirements

### Requirement: Shared panel content dispatch

The shell SHALL bind and refresh view-dependent panel content through one
ordered collection. It MUST route notifying edits through a shared observer
and preserve the separate region-only commit trigger. A direct content refresh
SHALL immediately satisfy pending work for that panel without suppressing a
later edit. Rebinding SHALL discard pending work for the outgoing surface.

#### Scenario: An explicit refresh consumes pending work [content_explicit]

- **WHEN** a notifying edit is followed by direct Layers and History refreshes before queued delivery
- **THEN** both panels refresh immediately and neither rebuilds again for that edit

#### Scenario: A burst updates the latest state [content_burst]

- **WHEN** two notifying edits arrive before queued delivery
- **THEN** Layers, History and Layer Comps each rebuild once and History includes both edits

#### Scenario: A region commit follows a notification [content_region]

- **WHEN** a stroke commits while an earlier notifying edit is awaiting the debounced pass
- **THEN** the panel contents reflect the stroke including its history entry

#### Scenario: Queued work cannot follow a document switch [content_switch]

- **WHEN** an edit queues a panel update and another document becomes active before delivery
- **THEN** Layers rebuilds once for the incoming document without repeating the outgoing work

#### Scenario: Explicit host refresh after binding [content_host]

- **WHEN** an explicit host refresh follows a bind and a timer is armed
- **THEN** the host refreshes immediately without rebinding or leaving a second refresh queued

#### Scenario: A visibility patch follows a structural edit [content_visibility_burst]

- **WHEN** a layer is added and a bounded visibility change patches another row before queued delivery
- **THEN** Layers MUST still rebuild once to show the new layer and the patched visibility

#### Scenario: Save follows an explicit Info refresh [content_save]

- **WHEN** a stroke is committed, Info is refreshed directly, and Save As succeeds before the pending panel pass
- **THEN** Info MUST show the saved path, file size and unmodified state

#### Scenario: Hiding the active layer updates Move controls [content_hidden_controls]

- **WHEN** a visibility edit hides the active layer while Move controls are visible
- **THEN** the controls MUST disappear without waiting for the panel debounce and a drag MUST leave the hidden layer unchanged

#### Scenario: Visibility affects command eligibility [content_visibility_commands]

- **WHEN** an unlocked layer is hidden before queued delivery
- **THEN** commands requiring a visible target MUST be disabled before the panel debounce

#### Scenario: Region delivery preserves queued layer selection [content_region_selection]

- **WHEN** a notifying edit selects new layers and a region commit follows before queued delivery
- **THEN** Layers MUST show the new selection on the next event turn

#### Scenario: History Brush sources after a stroke [content_history_source]

- **WHEN** a region-only commit captures a new history state, including when the oldest state drops and the index stays fixed
- **THEN** History MUST expose the newly selected row on the next event turn for History Brush source selection

#### Scenario: History reflects automatic save snapshots [content_save_snapshot]

- **WHEN** a save creates an automatic snapshot without a document notification
- **THEN** the panel pass MUST include that snapshot in History
