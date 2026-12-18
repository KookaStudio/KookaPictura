## ADDED Requirements

### Requirement: Effect list control bar

The dialog SHALL show, under the effect list, an icon bar with an `fx` menu button, an add-instance button, move-up and move-down buttons and a trash button, each with a tooltip; it SHALL not be shown for a group. The `fx` menu SHALL list the Show Effects master toggle and one toggle per effect row, then `Show All Effects`, `Delete Hidden Effects` and `Reset to Default List`. `Show All Effects` SHALL switch the master switch and every effect instance the style carries on. `Delete Hidden Effects` SHALL remove every effect instance that is off. `Reset to Default List` SHALL remove the second and later instances of a type that are off. Each list command SHALL be disabled when it would change nothing, and SHALL leave a legacy-only or unparsed effects block untouched. The move buttons SHALL never move an instance into another effect type. Every list command SHALL be a staged edit that OK commits in one "Layer Style" state and Cancel drops.

#### Scenario: Show All Effects turns every effect on [style-bar-show-all]
- **WHEN** a style with a Color Overlay and a Drop Shadow, both switched off, and its master switch off is opened and `Show All Effects` is chosen
- **THEN** both effects and the master switch are on and the canvas shows the overlay

#### Scenario: Delete Hidden Effects removes only the off instances [style-bar-delete-hidden]
- **WHEN** a style with two Color Overlays, the first off and the second on, and an off Drop Shadow has `Delete Hidden Effects` chosen
- **THEN** one Color Overlay remains, holding the second instance's settings, and no Drop Shadow remains

#### Scenario: Reset to Default List drops off extras [style-bar-reset-list]
- **WHEN** a style with three Strokes, the second off, has `Reset to Default List` chosen
- **THEN** the first and third Strokes remain, in that order, and the menu entry is then disabled

#### Scenario: Commands that change nothing are disabled [style-bar-enablement]
- **WHEN** the fx menu opens on a style whose effects are all on, with no extra instances
- **THEN** `Show All Effects`, `Delete Hidden Effects` and `Reset to Default List` are disabled

#### Scenario: Unparsed blocks stay untouched [style-bar-opaque]
- **WHEN** a list command runs on a legacy-only `lrFX` style
- **THEN** it reports no change and the block stays byte-for-byte the same

#### Scenario: Moves stay inside the effect type [style-bar-reorder-guard]
- **WHEN** the first instance of a repeated Color Overlay is selected, or the last one
- **THEN** move up, or move down respectively, is disabled, and a singleton effect's row enables neither

#### Scenario: The bar is icon-only with tooltips [style-bar-icons]
- **WHEN** the dialog opens on a pixel layer
- **THEN** the fx, add, up, down and trash buttons carry an icon and a tooltip and no text

#### Scenario: Effect names show as written [style-bar-menu-names]
- **WHEN** the fx menu opens
- **THEN** its Bevel & Emboss entry reads "Bevel & Emboss", with the ampersand shown and not taken as a mnemonic

#### Scenario: A removed selection stays on its effect type [style-bar-selection-fallback]
- **WHEN** the selected Stroke 3 is off and `Reset to Default List` removes it
- **THEN** the first Stroke row becomes the selected row and page

### Requirement: Effect defaults

Each effect page SHALL offer `Make Default` and `Reset to Default`; the other pages SHALL not. `Make Default` SHALL store the current instance's settings as the default for that effect type, kept across sessions. `Reset to Default` SHALL set the current instance's settings to the stored default, or to CS6's factory default when none is stored, as a staged edit that OK commits and Cancel drops. Contour shapes, inner gradient stops and the pattern are not part of a default.

#### Scenario: A stored default is restored [style-defaults-roundtrip]
- **WHEN** a Drop Shadow's size is set to 40 and Make Default is pressed, then the size is set to 2 and Reset to Default is pressed
- **THEN** the size is 40 and the page's control shows 40

#### Scenario: Factory defaults without a stored default [style-defaults-factory]
- **WHEN** no default is stored for Color Overlay, its opacity is 30, and Reset to Default is pressed
- **THEN** the opacity is 100 and the colour is red

#### Scenario: Defaults survive a new dialog [style-defaults-persist]
- **WHEN** a default is made in one dialog, the dialog is closed, and Reset to Default is pressed in a new one
- **THEN** the stored value is applied

#### Scenario: Only effect pages show the buttons [style-defaults-pages]
- **WHEN** Blending Options, Styles, or the Bevel Contour subpage is current
- **THEN** Make Default and Reset to Default are hidden, and they show on the Drop Shadow page
