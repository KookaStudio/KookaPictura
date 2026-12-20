## MODIFIED Requirements

### Requirement: Label and field scrubbing

Pressing and dragging horizontally on a `NumericField`'s label or its value SHALL
scrub the value by one step per pixel with a short press dead zone. The label
and suffix SHALL display a pointing hand with horizontal arrows on hover and
while scrubbing. Releasing SHALL commit the edit as exactly one undo step. A modifier SHALL scale the scrub sensitivity: `Shift` for a coarse step and
`Ctrl` for a fine step. The whole press-drag-release SHALL preview live and add
no history state until release.

#### Scenario: Dragging the label scrubs the value [lpn_scrub]

- **WHEN** the user presses a `NumericField`'s label and drags horizontally past
  the dead zone
- **THEN** the value changes by the dragged step count, previews live, and one
  undo step is added on release

#### Scenario: A modifier scales the scrub sensitivity [lpn_scrub_mod]

- **WHEN** the same horizontal drag is made with `Shift` held and then with `Ctrl`
  held
- **THEN** the `Shift` drag changes the value by a coarser amount than the plain
  drag and the `Ctrl` drag by a finer amount

#### Scenario: A drag adds one undo state only at release [lpn_scrub_commit]

- **WHEN** a scrub previews several values and is then released
- **THEN** no undo state is added during the drag and exactly one is added on
  release

#### Scenario: Label and suffix show the scrub cursor [lpn_scrub_cursor]

- **WHEN** a pointer hovers or scrubs on a numeric field's label or suffix
- **THEN** the cursor shows a pointing hand between left and right arrows
