# Spec Delta

## MODIFIED Requirements

### Requirement: Paths panel menu

The Paths panel menu SHALL wire New Path…, Duplicate Path, Delete Path, Save
Path…, Make Work Path…, Make Selection…, Fill Path…, Fill Subpath…, Stroke
Path…, Stroke Subpath…, Clipping Path… and Panel Options… to the panel. Each
entry SHALL be enabled only when it applies: New Path… and Panel Options…
with a document open (Panel Options… always); Duplicate Path with a saved
path selected; Delete Path with a saved path, the Work Path or a vector mask
selected; Save Path… with the Work Path selected; Make Work Path… with a
selection; Make Selection…, Fill Path… and Stroke Path… with any path row
selected; Fill Subpath… and Stroke Subpath… with subpaths of the targeted path
selected by the Path Selection or Direct Selection tool; Clipping Path… with
at least one saved path. New Path… SHALL ask for a name defaulting to the
next free "Path n". Close and Close Tab Group SHALL remain.

#### Scenario: Entries follow the panel state [menu_states]

- **WHEN** the Paths panel menu opens on a document with a selection and only a Work Path selected
- **THEN** Save Path…, Delete Path, Make Work Path…, Make Selection…, Fill Path… and Stroke Path… are enabled, and Duplicate Path, Fill Subpath…, Stroke Subpath… and Clipping Path… are disabled

#### Scenario: Subpath rows follow the tool selection [menu_subpath_states]

- **WHEN** the Path Selection tool selects one subpath of the active Work Path and the panel menu opens
- **THEN** Fill Subpath… and Stroke Subpath… are enabled

#### Scenario: New Path asks for a name [menu_new_path]

- **WHEN** New Path… is chosen from the panel menu and the name "Outline" is entered
- **THEN** a saved path named "Outline" is added and active
