## ADDED Requirements

### Requirement: The Raw tab strip matches the dock widget groups

Each tab in the Pictura Raw tab strip SHALL be as wide as its icon and padding
rather than stretching across the column. The strip and its inactive tabs SHALL
use the dock widget group's strip colour. The selected tab SHALL use the
theme's active-tab colour, which differs from the strip in every theme.

#### Scenario: Tabs keep their own width [raw_dialog_tabs_fit_icons]

- **WHEN** the dialog is shown and then widened
- **THEN** every tab keeps the same icon-sized width and the strip has empty space after the last tab

#### Scenario: Tabs follow the UI scale [raw_dialog_tabs_ui_scale]

- **WHEN** the dialog opens at 75%, 100% and 150% UI scale
- **THEN** the icons scale with the tabs and have equal padding on both sides

#### Scenario: Inactive tabs use the group strip colour [raw_dialog_tab_colours]

- **WHEN** the dialog is shown
- **THEN** an inactive tab and the empty part of the strip have the theme's `surface-header` colour

#### Scenario: The selected tab is visible in every theme [raw_dialog_selected_tab]

- **WHEN** the dialog is shown in each theme family
- **THEN** the selected tab has the `surface-tab-active` colour and differs from the inactive tabs

### Requirement: The Raw settings column follows the workspace panels

The settings panel SHALL use the workspace panel background, with separators one
shade darker than that background. The Auto and Default buttons SHALL be centred
in the column. The column SHALL be about 320 px wide by default at 100% UI scale
and SHALL grow when its contents need more room.

#### Scenario: Panel and separator colours [raw_dialog_panel_colours]

- **WHEN** the Basic tab is shown
- **THEN** the panel has the `surface-panel` colour and its separators have the `border-panel` colour

#### Scenario: Auto and Default are centred [raw_dialog_buttons_centred]

- **WHEN** the Basic tab or the HSL / Grayscale tab is shown
- **THEN** its Auto and Default buttons, taken together, are centred in the panel

#### Scenario: Default column width [raw_dialog_column_width]

- **WHEN** the dialog opens for a filter or for a raw file at 100% UI scale
- **THEN** the settings column is about 320 px wide and no panel is wider than the space it has

#### Scenario: The column grows for wide contents [raw_dialog_column_grows]

- **WHEN** a panel needs more than the default width
- **THEN** the column widens so the whole panel is visible, and returns to its default width when the need goes away

### Requirement: Raw numeric inputs are quick to overwrite

Clicking a numeric input in the dialog SHALL select its entire value, while
dragging across it SHALL still select part of it. A field that accepts negative
values SHALL show a leading `+` on a positive value and no sign on zero. A field
that cannot be negative SHALL stay unsigned.

#### Scenario: A click selects the value [raw_dialog_click_selects]

- **WHEN** the user clicks a slider's field, a tool option field or the zoom box
- **THEN** its entire value is selected and typing replaces it

#### Scenario: Positive values carry a sign [raw_dialog_plus_sign]

- **WHEN** fields that accept negative values show a positive value, a negative value and zero, and a field that cannot be negative shows a positive value
- **THEN** they read with `+`, with `-`, unsigned and unsigned, and a value typed with or without `+` is accepted

### Requirement: Raw sliders have a slim track and activate their field

The slider track SHALL be drawn 6 px high including a 1 px outline. The pointer's
tip SHALL align with the top of the track and nothing SHALL be drawn above it.
Pressing or dragging a slider that has a numeric field, or dragging its name, SHALL focus that field and
select its entire updated value.

#### Scenario: Track and pointer geometry [raw_dialog_slider_geometry]

- **WHEN** a slider and a range slider are drawn
- **THEN** the track is 6 px high with a 1 px outline and each pointer starts at the top of the track

#### Scenario: Dragging a slider activates its field [raw_dialog_slider_activates_field]

- **WHEN** the user presses a slider's pointer, drags it, releases it and types a number
- **THEN** the field has focus with the updated value selected throughout, and the typed number replaces it

#### Scenario: Dragging a slider's name activates its field [raw_dialog_name_scrub_activates_field]

- **WHEN** one slider's field has focus and the user drags another slider's name, then types a number
- **THEN** the number replaces the dragged slider's value and the first slider is unchanged
