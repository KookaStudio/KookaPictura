## MODIFIED Requirements

### Requirement: Input-family consistency

Every text input, editable input, and select SHALL share one surface definition:
the same background token, the same border token, the same focus treatment, the
same disabled treatment, and the same rendered height, declared once in the
global stylesheet. The numeric field, the editable combo box's inner editor, and
the options-bar workspace switcher SHALL resolve to that same definition. Input, editable-input, and select
text SHALL use a single shared size one pixel under the application default, so
no input family member disagrees. The down/up arrows SHALL use the bundled
Sol Down and Up geometry. The numeric field's arrow and spin-box arrows SHALL
be tinted at render time. The select's drop-down SHALL use the same geometry
in the family's foreground colour, with a dimmed disabled variant. The select's drop-down cell
SHALL be flat and SHALL reserve the value's trailing space so the arrow never
overlaps the value. Spin-box arrows SHALL use the same geometry.

#### Scenario: One input surface [ds_input_family_surface]

- **WHEN** a line edit, spin box, combo box, or editable combo box is shown at
  rest, hovered, focused, or disabled
- **THEN** its state styling resolves to the shared input tokens, and the
  editable combo's inner editor adds no second frame

#### Scenario: One shared input text size [ds_input_family_font]

- **WHEN** the global stylesheet is built
- **THEN** every input, editable input, and select rule uses the same font size,
  one pixel under the application default

#### Scenario: One shared input height [ds_input_family_height]

- **WHEN** a line edit, combo box, and spin box are shown together
- **THEN** they render at the same height, the spin box's button floor carried to
  the other inputs

#### Scenario: The select and workspace switcher match [ds_input_family_select]

- **WHEN** a combo box and the workspace switcher are shown
- **THEN** both draw the shared input surface, a flat drop-down cell that reserves
  the value's trailing space, and the same dropdown arrow in the family
  foreground colour

#### Scenario: The chevron follows the family [ds_input_family_chevron]

- **WHEN** the theme family changes
- **THEN** every select and spin-box arrow is drawn in the new family's
  foreground colour, with fixed-color copies sharing the bundled Down
  alpha mask and the Up icon pointing in the opposite direction
