## MODIFIED Requirements

### Requirement: Tree content and state

The system SHALL present a three-level tree: action set, action, and recorded
step. The tree SHALL use three columns in this order: inclusion check, modal
control, and name. Each icon column SHALL paint a single custom icon (a check
mark for inclusion, a dialog box for modal) and SHALL NOT draw a native check
indicator beside it. Set, action, and step rows SHALL show their expansion state
and a disclosure control. A step row SHALL show its name and whether it is a
recorded command or an inserted stop, menu-item, path, or conditional step;
expanding it SHALL show its recorded parameters when the step carries them. The
tree SHALL use `uniformRowHeights` and SHALL NOT expand every node by default. Expanded state SHALL be preserved across save and reload.

#### Scenario: Icon columns paint one glyph each [ap_tree_icons]

- **WHEN** the Actions tree paints an included or modal row
- **THEN** the inclusion and modal columns each show one custom icon, with no duplicate native check-box indicator, and clicking either column toggles that state

### Requirement: Recording controls

The system SHALL provide Start Recording, Stop Recording, Record Again, and
Allow Tool Recording. Starting recording SHALL begin at the selected action or
step insertion point, or append to the last action of a selected non-empty set;
an empty or absent selection SHALL be refused. Stopping SHALL retain the recorded
steps, and Escape SHALL also stop recording. Record Again SHALL step through an
existing action's modal steps so their values can be re-captured. Allow Tool
Recording SHALL be a checkable panel option and SHALL default on so tool strokes
are recorded out of the box; a session that persisted the earlier off default
SHALL migrate to on once. While recording, the Record button and the panel state
SHALL show that recording is active. Recording and playback SHALL be mutually
exclusive.

#### Scenario: Tool recording defaults on [ap_tool_default]

- **WHEN** a fresh session or an old session that saved the off default starts
- **THEN** Allow Tool Recording is on and a completed Brush stroke is recorded
