## MODIFIED Requirements

### Requirement: Default library and reset

The system SHALL ship one project-authored default set named `Default Actions`
containing Vignette (selection), Duplicate Layer, Flatten Image, Grayscale, and
Resize to 1000 px, with a distinct button color per action. Vignette (selection)
SHALL be the first action and SHALL contain, in order: Make snapshot, Feather
(radius 5 pixels), Layer Via Copy, Show current layer (With Toggle Others), Make
layer, Fill (white, opacity 100%, Normal mode), and Move current layer (to
previous layer). Resize to 1000 px SHALL record Image Size with width 1000 px,
constrain-proportions on, and Bicubic resampling. The default set SHALL contain
no Adobe preset action and SHALL NOT be discovered as an installed `.atn` set.
Reset Actions SHALL replace the library with the default set on OK and append it
on Append; Append SHALL use a unique name (`Default Actions 2`, …) when the
default set already exists. Clear All Actions SHALL empty the library.

#### Scenario: Reset replaces the library [ae_reset_replace]

- **WHEN** Reset Actions is confirmed with OK
- **THEN** the library contains exactly the default set

#### Scenario: Reset appends the default set [ae_reset_append]

- **WHEN** Reset Actions is confirmed with Append
- **THEN** the existing library is kept and the default set is appended

#### Scenario: Clear All empties the library [ae_clear_all]

- **WHEN** Clear All Actions is confirmed
- **THEN** the library has no sets and the panel shows its empty state

#### Scenario: Default set is project-authored [ae_default_provenance]

- **WHEN** the default set is inspected
- **THEN** it contains only the five documented actions and no Adobe preset name

#### Scenario: Vignette action has the documented steps [ae_vignette_steps]

- **WHEN** the Vignette (selection) action is inspected
- **THEN** it is the first action in `Default Actions`, has seven enabled steps
  with modal replay off in the documented order, and carries the documented
  command ids and parameter values

## ADDED Requirements

### Requirement: Default Vignette action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Vignette (selection)`
action that replays without manual setup on the active document. It SHALL make a
full-document history snapshot of the current history state, feather the active
selection by 5 pixels, run Layer Via Copy, show only the current layer (With
Toggle Others), create a new layer, fill the active selection with white at 100%
opacity in Normal mode, and move the new layer to the previous layer (one step
down). All seven steps SHALL be app-native commands with dialog replay off; a
document with no active selection SHALL fail playback with a named error and
leave the layer stack unchanged. The action SHALL be independently authored and
SHALL NOT claim Adobe `.atn` preset provenance.

#### Scenario: Vignette replays with a selection [ae_default_vignette_play]

- **WHEN** Vignette (selection) is played on a document with an active selection
- **THEN** it creates the history snapshot, feathers the selection, copies the
  selection to a new layer, isolates that layer, creates and fills a white layer,
  moves the white layer below the copied layer, and finishes without an error

#### Scenario: Vignette refuses without a selection [ae_default_vignette_selection]

- **WHEN** Vignette (selection) is played on a document with no active selection
- **THEN** playback stops with a named error and the layer stack is unchanged
