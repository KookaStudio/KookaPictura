## MODIFIED Requirements

### Requirement: Tree content and state

The system SHALL present a three-level tree: action set, action, and recorded
step. The tree SHALL use three columns in this order: inclusion check, modal
control, and name. Each icon column SHALL paint a single custom icon (a check
mark for inclusion, a dialog box for modal) and SHALL NOT draw a native check
indicator beside it. Set, action, and step rows SHALL show their expansion state
and a disclosure control. A step row SHALL show its name and whether it is a
recorded command or an inserted stop, menu-item, path, or conditional step;
expanding it SHALL show its recorded parameters when the step carries them. A
stop step SHALL show its `Message: “…”` row and, when Allow Continue is set, a
`With Continue` row. The tree SHALL use `uniformRowHeights` and SHALL NOT expand
every node by default. Expanded state SHALL be preserved across save and reload.

#### Scenario: Three levels and columns render [ap_tree_shape]

- **WHEN** the library contains a set, an action, and steps
- **THEN** the set, action, and steps render in that order with check, modal, and name columns

#### Scenario: Icon columns paint one glyph each [ap_tree_icons]

- **WHEN** the Actions tree paints an included or modal row
- **THEN** the inclusion and modal columns each show one custom icon, with no duplicate native check-box indicator, and clicking either column toggles that state

#### Scenario: Expansion follows stored state [ap_tree_expansion]

- **WHEN** a set, action, or step is expanded or collapsed
- **THEN** the new state is reflected immediately and is preserved when the panel is reopened

#### Scenario: Alt-click expands a subtree [ap_tree_alt_expand]

- **WHEN** Alt/Option is held while a set or action disclosure control is clicked
- **THEN** all actions in the set or all steps in the action expand or collapse together

#### Scenario: Stop step shows its message and continue row [ap_tree_stop_params]

- **WHEN** a stop step has a message and Allow Continue set
- **THEN** expanding it shows the quoted message row and a With Continue row
