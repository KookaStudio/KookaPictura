## MODIFIED Requirements

### Requirement: The Raw tab strip matches the dock widget groups

Each tab in the Pictura Raw tab strip SHALL be as wide as its icon and padding
rather than stretching across the column. The strip and its inactive tabs SHALL
use a strip colour one step darker than the dialog. The selected tab SHALL use the
theme's active-tab colour, which differs from the strip in every theme.

#### Scenario: Tabs keep their own width [raw_dialog_tabs_fit_icons]

- **WHEN** the dialog is shown and then widened
- **THEN** every tab keeps the same icon-sized width and the strip has empty space after the last tab

#### Scenario: Tabs follow the UI scale [raw_dialog_tabs_ui_scale]

- **WHEN** the dialog opens at 75%, 100% and 150% UI scale
- **THEN** the icons scale with the tabs and have equal padding on both sides

#### Scenario: Inactive tabs use the group strip colour [raw_dialog_tab_colours]

- **WHEN** the dialog is shown
- **THEN** an inactive tab and the empty part of the strip have the same darker strip colour

#### Scenario: The selected tab is visible in every theme [raw_dialog_selected_tab]

- **WHEN** the dialog is shown in each theme family
- **THEN** the selected tab has the `surface-tab-active` colour and differs from the inactive tabs

### Requirement: The Raw settings column follows the workspace panels

The settings panel SHALL use the dialog background, with separators one
shade darker than that background. The Auto and Default buttons SHALL be centred
in the column. The column SHALL be about 320 px wide by default at 100% UI scale
and SHALL grow when its contents need more room.

#### Scenario: Panel and separator colours [raw_dialog_panel_colours]

- **WHEN** the Basic tab is shown
- **THEN** the panel has the dialog background colour and its separators have the `raw-strip` colour

#### Scenario: Auto and Default are centred [raw_dialog_buttons_centred]

- **WHEN** the Basic tab or the HSL / Grayscale tab is shown
- **THEN** its Auto and Default buttons, taken together, are centred in the panel

#### Scenario: Default column width [raw_dialog_column_width]

- **WHEN** the dialog opens for a filter or for a raw file at 100% UI scale
- **THEN** the settings column is about 320 px wide and no panel is wider than the space it has

#### Scenario: The column grows for wide contents [raw_dialog_column_grows]

- **WHEN** a panel needs more than the default width
- **THEN** the column widens so the whole panel is visible, and returns to its default width when the need goes away

### Requirement: Basic tracks show what each control does

The slider tracks on the Pictura Raw Basic tab SHALL use these treatments, for
a filter and for a raw file: Temperature from dark blue to yellow; Tint from
vivid green to vivid magenta; Exposure, Shadows and Blacks from black to white;
Highlights and Whites from mid gray to white; Contrast and Clarity black and white dashes over dark gray across the full track that strengthen toward the
end; Vibrance and Saturation the full hue spectrum from start to end. The colours SHALL NOT change with the slider's value, and both ends of
every track SHALL differ from the panel background in every theme.

#### Scenario: Colour and tone tracks [raw_dialog_basic_track_colours]

- **WHEN** the Basic tab is shown for a filter or for a raw file
- **THEN** the Temperature, Tint, Exposure, Shadows, Blacks, Highlights and Whites tracks start and end in their stated colours

#### Scenario: Contrast and Clarity end in dashes [raw_dialog_dashed_tracks]

- **WHEN** the Contrast and Clarity tracks are drawn
- **THEN** both halves have alternating black and white dashes that are faint near the start and full strength at the end

#### Scenario: Vibrance and Saturation end in the spectrum [raw_dialog_spectrum_tracks]

- **WHEN** the Vibrance and Saturation tracks are drawn
- **THEN** the full track passes through red, yellow, green, cyan, blue and magenta

#### Scenario: Values do not tint the tracks [raw_dialog_untinted_tracks]

- **WHEN** a Basic slider moves from its minimum to its maximum
- **THEN** the track colours away from the pointer stay the same

#### Scenario: Tracks stand out from the panel [raw_dialog_tracks_against_panel]

- **WHEN** the Basic tab is shown in each theme family
- **THEN** the start and end of every track differ from the panel background

### Requirement: Raw slider feedback and direct entry

The dialog SHALL distinguish hovered, active and disabled pointers, keep Basic tracks free of value fills and support editing both Lens hue endpoints.

#### Scenario: Range edits stay ordered [raw_lens_edit]
- **WHEN** a user types, steps or drags a Purple or Green Hue limit
- **THEN** the two fields and pointers stay ordered, clamped and synchronized with both setting keys

#### Scenario: Slider feedback [raw_slider_feedback]
- **WHEN** a user changes a Basic slider and presses its pointer
- **THEN** the ramp is unchanged across the full width away from the pointer and the pointer changes appearance while pressed and when disabled

## ADDED Requirements

### Requirement: Raw panel and preview controls
The dialog SHALL provide original Sol-style icons, histogram clipping toggles, uniform Detail grooves and Lens-specific controls.

#### Scenario: Panel presentation [raw_panel_icons]
- **WHEN** the user inspects the tab bar, Detail and Lens and toggles histogram triangles
- **THEN** tabs carry function-specific icons, Detail grooves are solid grey, Lens shows distortion cues and separate hue ramps, and clipping toggles remain functional

### Requirement: Raw curve editing
The dialog SHALL support graph-based region boundaries and point coordinate entry.

#### Scenario: Parametric controls [raw_parametric]
- **WHEN** the user hovers and drags the three split handles
- **THEN** their values appear on the right, handles stay ordered and four black-to-white tone sliders remain

#### Scenario: Point controls [raw_points]
- **WHEN** selected point coordinates are edited
- **THEN** the point and curve settings update

### Requirement: Raw preview navigation and detail
The preview SHALL use shared zoom interactions, pyramid detail and icon-based controls.

#### Scenario: Preview gestures [raw_navigation]
- **WHEN** the user zooms with the shared field, mouse or keyboard (including shifted plus) and pans with the middle button
- **THEN** zoom and position follow the navigation controls

#### Scenario: Comparison controls [raw_comparison_icons]
- **WHEN** the toolbar and comparison actions are used
- **THEN** icons identify their actions and comparison state

#### Scenario: Zoomed detail [raw_detail_zoom]
- **WHEN** a large translucent layer preview is magnified
- **THEN** the visible region uses the appropriate detail level without compositing the thumbnail twice
