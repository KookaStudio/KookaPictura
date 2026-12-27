# ui/panel-refresh-lifecycle Specification

## Purpose

Defines when the shell re-binds docked panels to the active document surface and
when it refreshes their contents, so one edit updates every panel once without
rebuilding the dock.

## Requirements

### Requirement: Dock rebinding follows the active document surface

The shell SHALL bind docked panels to the active document view and canvas, and
SHALL rebind them only when the active view, the active canvas, or the document
generation changes. A surface change with no filter commit running on the new
view MUST rebind immediately; a running filter commit defers the bind until that
commit lands. An edit or preview on an unchanged surface MUST refresh panel
contents without re-binding the view. Closing a document that is neither the
active surface nor the surface the dock is bound to MUST NOT rebind.

#### Scenario: A document surface change rebinds the dock [panel_surface_change]

- **WHEN** the active document, its active window canvas, or its document
  generation changes and no filter commit is running on the new view
- **THEN** every docked panel is bound to the new surface and refreshed once
- **AND WHEN** a filter commit is running on the new view
- **THEN** the bind is deferred until that commit lands

#### Scenario: An edit or preview on the same surface refreshes in place [panel_edit_in_place]

- **WHEN** an edit commits or a region preview presents and the active view,
  active canvas, and document generation are unchanged
- **THEN** the docked panels refresh their contents without re-binding their view

#### Scenario: A committed edit does not rebind the dock [panel_no_rebind]

- **WHEN** a notifying edit commits on an unchanged document surface
- **THEN** no docked panel is re-bound to its view

#### Scenario: Closing an unbound inactive document does not rebind [panel_inactive_close]

- **WHEN** a document that is neither active nor bound to the dock is closed
- **THEN** no docked panel is re-bound and the dock rebind count is unchanged

#### Scenario: Closing the bound inactive document rebinds before freeing [panel_bound_close]

- **WHEN** a deferred bind leaves the dock bound to a document that is not
  active, and that document is closed
- **THEN** the dock is rebound before the bound view is freed

### Requirement: One refresh per committed edit

For a committed edit whose outcome notifies, the shell's debounced panel pass
SHALL refresh each docked panel at most once. A panel that already refreshes
itself from that edit's notification MUST NOT be refreshed again by the pass, so
the Layers panel rebuilds exactly once per edit.

#### Scenario: A committed edit refreshes Layers once [panel_layers_once]

- **WHEN** a notifying edit commits on an unchanged document surface
- **THEN** the Layers panel refreshes exactly once and the debounced pass does not
  rebuild it again

#### Scenario: A background change does not suppress the active panels [panel_background_change]

- **WHEN** a background document emits a change notification and then the active
  document commits a notifying edit
- **THEN** the active document's Layers panel still refreshes exactly once for
  that edit

### Requirement: A region-only stroke commit refreshes dependent panels

A committed paint stroke presents through the region path without a document
notification. After that commit, the debounced panel pass SHALL refresh the
panels whose contents depend on the document pixels or the history: Layers,
History, Histogram, Navigator, and Channels. Their contents MUST reflect the
committed pixels and the new history state.

#### Scenario: A stroke commit still refreshes the panels [panel_stroke_refresh]

- **WHEN** a paint stroke commits through the region path
- **THEN** after the debounce the Layers, History, Histogram, Navigator, and
  Channels panels reflect the new pixels and history state

### Requirement: A visibility toggle patches rows without a Layers rebuild

A visibility edit whose influence is bounded SHALL update the affected
Layers-panel rows in place and MUST NOT rebuild the panel's snapshot or its
thumbnails. The edit SHALL still record its history state and the debounced
panel pass SHALL still refresh the other docked panels, History included. An
unbounded visibility edit, which already needs a full recomposite, keeps that
rebuild. A solo visibility edit, which changes every row, SHALL keep the full
rebuild.

#### Scenario: The eye toggle patches the row in place [pl_visibility_eye]

- **WHEN** the user toggles a layer's eye on a document with many layers
- **THEN** the row shows the new visibility and the Layers panel rebuilds no
  snapshot or thumbnail

#### Scenario: A non-panel visibility edit patches the row [pl_visibility_external]

- **WHEN** a menu command, the Properties panel, or the control bridge changes a
  layer's visibility
- **THEN** the affected row shows the new visibility without a snapshot rebuild

#### Scenario: The next edit still rebuilds [pl_visibility_following]

- **WHEN** a non-visibility edit commits after a visibility toggle
- **THEN** the Layers panel rebuilds its snapshot once for that edit

#### Scenario: A solo edit rebuilds every row [pl_visibility_solo]

- **WHEN** a solo visibility edit sets one layer visible and every other node
  hidden
- **THEN** the Layers panel rebuilds its snapshot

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
