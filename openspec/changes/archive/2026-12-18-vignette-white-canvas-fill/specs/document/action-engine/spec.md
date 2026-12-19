## MODIFIED Requirements

### Requirement: Default Vignette action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Vignette (selection)`
action that replays without manual setup on the active document. It SHALL make a
full-document history snapshot of the current history state, feather the active
selection by 5 pixels, run Layer Via Copy, show only the current layer (With
Toggle Others), create a new layer, fill that new layer across the full canvas
with white at 100% opacity in Normal mode (ignoring the active selection), and
move the new layer to the previous layer (one step down). All seven steps SHALL
be app-native commands with dialog replay off; a document with no active
selection SHALL fail playback with a named error and leave the layer stack
unchanged. The action SHALL be independently authored and SHALL NOT claim Adobe
`.atn` preset provenance.

#### Scenario: Vignette replays with a selection [ae_default_vignette_play]

- **WHEN** Vignette (selection) is played on a document with an active selection
- **THEN** it creates the history snapshot, feathers the selection, copies the
  selection to a new layer, isolates that layer, creates a white layer across
  the full canvas, moves the white layer below the copied layer, and finishes
  without an error

#### Scenario: Vignette refuses without a selection [ae_default_vignette_selection]

- **WHEN** Vignette (selection) is played on a document with no active selection
- **THEN** playback stops with a named error and the layer stack is unchanged

## MODIFIED Requirements

### Requirement: Persisted palettes upgrade compiled-in default actions

When loading an `Actions Palette.psp` written before a new compiled-in default
action existed, the system SHALL add the missing compiled-in default actions to
the `Default Actions` set once. Existing actions, edits, and order SHALL be
preserved, and the new Vignette (selection) action SHALL be inserted first.
Revision 2 SHALL update an existing Vignette action's Fill step to fill the
whole layer, without re-adding an action the user deliberately deleted. The
session SHALL record the applied default-actions revision so that a later
deliberate deletion is not undone on the next launch.

#### Scenario: Older palette gains Vignette [ae_default_palette_upgrade]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Vignette (selection), or has the older Vignette Fill step without
  whole-layer scope, and the recorded revision is below the current one
- **THEN** Vignette (selection) is inserted first if missing, its existing Fill
  step gains whole-layer scope, existing actions remain, and the current
  default-actions revision is persisted
