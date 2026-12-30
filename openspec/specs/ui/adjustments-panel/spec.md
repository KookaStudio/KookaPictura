# ui/adjustments-panel Specification

## Purpose
The Adjustments panel surface: an always-visible icon grid that creates adjustment and fill layers in one click and hands editing to the Properties panel, matching the CS6 panel.

## Requirements

### Requirement: Adjustment icon creates and selects an adjustment layer

Clicking an adjustment icon SHALL create an adjustment layer of that kind through the same path as the panel menu, select the new layer, and expose its controls in the Properties panel. Creating the layer SHALL be undoable.

#### Scenario: Clicking an adjustment icon creates the layer

- **WHEN** an adjustment icon is clicked with a document open
- **THEN** a new adjustment layer of that kind is added above the active layer, becomes the selection, and its controls appear in the Properties panel

#### Scenario: Creating an adjustment is undoable

- **WHEN** an adjustment icon is clicked and then Undo is invoked
- **THEN** the created adjustment layer is removed and the layer stack returns to its prior state

### Requirement: Panel menu preserved

The Adjustments panel menu SHALL keep its existing rows (the sixteen adjustment
kinds in CS6 order, then Light, Clarity and Dehaze, Add Mask by Default, Clip to Layer) and SHALL remain a
working alternative create path. The menu rows use the existing hyphenated row
texts (`Brightness-Contrast`, `Hue-Saturation`); the grid labels are the CS6
display names and need not match the row texts verbatim. **Add Mask by Default
SHALL be an enabled checkable preference** whose state reflects the session and
whose toggle governs whether a newly created adjustment layer receives a mask.
`Clip to Layer` SHALL remain a checkable row.

#### Scenario: Panel menu still lists the adjustment kinds

- **WHEN** the Adjustments panel menu is opened
- **THEN** it lists Brightness-Contrast, Levels, Curves, Exposure, Vibrance, Hue-Saturation, Color Balance, Black & White, Photo Filter, Channel Mixer, Color Lookup, Invert, Posterize, Threshold, Gradient Map, Selective Color, Light, Clarity and Dehaze, Add Mask by Default, and Clip to Layer, in that order

#### Scenario: Add Mask by Default is a working toggle [adj_add_mask_default_toggle]

- **WHEN** the user toggles Add Mask by Default in the Adjustments panel menu
- **THEN** the row's check state follows the preference and the next created adjustment layer honors it

### Requirement: Fill icons route to the fill-layer editors

Clicking the Solid Color, Gradient, or Pattern icon SHALL create a fill layer
of that type with the current defaults and then open its type editor, leaving
the default layer in place if the editor is cancelled. The Pattern icon SHALL be
enabled whenever a document is open, because the built-in pattern library is
always available, and SHALL NOT carry a no-patterns reason, matching the Layer
menu.

#### Scenario: Solid Color icon opens the solid-color flow

- **WHEN** the Solid Color icon is clicked
- **THEN** a Solid Color fill layer is created with the default content and its editor opens

#### Scenario: Pattern icon is inert

- **WHEN** no document is open or no pattern is available from the document or the built-in library and the Pattern icon is shown
- **THEN** the icon is disabled with the no-patterns reason

#### Scenario: Pattern follows the document's patterns [adj_pattern_icon]

- **WHEN** the open document contains no embedded pattern resources and the Pattern icon is clicked
- **THEN** a Pattern fill layer is created with a built-in pattern and its editor opens, and cancelling leaves the default layer in place

### Requirement: Grid enablement follows the document

Without an open document, the grid SHALL be disabled. With a document open, every
grid entry SHALL be enabled, including Pattern, because the built-in pattern
library is always available.

#### Scenario: No document disables the grid

- **WHEN** no document is open
- **THEN** every grid entry is disabled

#### Scenario: A document enables the grid

- **WHEN** a document is open
- **THEN** every grid entry is enabled, including Pattern on a document with no embedded pattern resources

### Requirement: Narrow panel layout

When the panel is too narrow to fit all entries on one row, the grid SHALL wrap to additional rows or scroll so every entry remains reachable; no entry SHALL be hidden.

#### Scenario: Narrow panel wraps the grid

- **WHEN** the panel width is reduced below the width of one full row
- **THEN** entries flow onto additional rows and all twenty-one entries remain visible and clickable

### Requirement: Adjustment mask defaults

The system SHALL provide an `Add Mask by Default` preference, defaulting to
enabled and persisted in the session store. When it is enabled, a newly created
adjustment layer SHALL receive a layer mask: the active selection's mask when a
selection exists, otherwise a white document-sized mask. When it is disabled,
the new adjustment layer SHALL have no mask. After a successful creation with a
mask, the new layer's mask SHALL become the view's mask edit target, with mask
solo mode off, so painting and filling edit the mask immediately; without a
mask, the layer thumbnail SHALL be the active target.

#### Scenario: A selection becomes the adjustment mask [adj_mask_from_selection]

- **WHEN** Add Mask by Default is enabled, a selection is active, and an adjustment layer is created
- **THEN** the layer carries a mask built from the selection and that mask is the active target

#### Scenario: No selection creates a white adjustment mask [adj_mask_white]

- **WHEN** Add Mask by Default is enabled, no selection is active, and an adjustment layer is created
- **THEN** the layer carries a white document-sized mask and that mask is the active target, not mask solo mode

#### Scenario: Disabling the preference creates no mask [adj_mask_off]

- **WHEN** Add Mask by Default is disabled and an adjustment layer is created
- **THEN** the layer has no mask and its layer thumbnail is the active target

### Requirement: Adjustments panel surface

The Adjustments panel, its scroll viewport, and its grid host SHALL paint the
same `${surface}` background as the other panel surfaces, using the Styles
panel as the reference, instead of the darker `QPalette::Base` that a
`QScrollArea` viewport defaults to. The background SHALL follow the active theme
family and brightness level.

#### Scenario: Adjustments surface matches the other panels [adj_panel_surface]

- **WHEN** the Adjustments panel is displayed in a panel column beside another panel
- **THEN** the panel, its scroll viewport, and its grid host render the same background colour as that panel's surface

#### Scenario: The surface follows the theme [adj_panel_surface_theme]

- **WHEN** the theme family or brightness level changes while the Adjustments panel is displayed
- **THEN** the panel, its scroll viewport, and its grid host repaint with the new `${surface}` colour

### Requirement: Adjustments panel icon grid with Light

The Adjustments panel SHALL display an always-visible icon grid instead of an empty placeholder. The grid SHALL contain twenty-one entries in a fixed order: the three fill-layer types first (Solid Color, Gradient, Pattern), then the sixteen adjustment types in CS6 order (Brightness/Contrast, Levels, Curves, Exposure, Vibrance, Hue/Saturation, Color Balance, Black & White, Photo Filter, Channel Mixer, Color Lookup, Invert, Posterize, Threshold, Gradient Map, Selective Color), then Light and Clarity and Dehaze. Each entry SHALL show an icon only (no text label) and SHALL carry a tooltip naming the adjustment or fill type.

#### Scenario: Grid shows all twenty entries in order

- **WHEN** the Adjustments panel is displayed with a document open
- **THEN** the grid shows twenty-one entries. The original twenty remain in order, starting with Solid Color, Gradient, Pattern, Brightness/Contrast, Levels, Curves, Exposure, Vibrance, Hue/Saturation, Color Balance, Black & White, Photo Filter, Channel Mixer, Color Lookup, Invert, Posterize, Threshold, Gradient Map, Selective Color and Light. Clarity and Dehaze follows Light as the twenty-first entry. Each entry has an icon and a tooltip naming it

#### Scenario: Grid entries carry tooltips

- **WHEN** the pointer hovers a grid entry
- **THEN** a tooltip names the adjustment or fill type

### Requirement: Alt-click and the panel menu create through the New Layer dialog

A plain click on an Adjustments panel adjustment icon SHALL create the
adjustment layer without a dialog. An Alt/Option-click on an adjustment icon,
and any choice of an adjustment row in the panel menu, with or without a
modifier, SHALL open the New Layer dialog, then create the layer with the
dialog's options on OK and nothing on Cancel. The panel
menu rows SHALL keep the enablement of the matching Layer > New Adjustment Layer
command. While a transform is pending, an adjustment icon SHALL create nothing
and open no dialog, plain or Alt-clicked.

#### Scenario: Alt-clicking an icon opens the dialog [adj_icon_alt_dialog]

- **WHEN** the Levels icon is Alt-clicked and the New Layer dialog is accepted with name `Alt Levels`
- **THEN** one Levels adjustment layer named `Alt Levels` is added and selected

#### Scenario: A pending transform blocks the icons [adj_icon_transform_pending]

- **WHEN** a transform is pending and the Levels icon is Alt-clicked
- **THEN** no dialog opens and the layer count is unchanged

#### Scenario: A panel-menu choice opens the dialog [adj_panel_menu_dialog]

- **WHEN** the panel menu's Levels row is chosen without a modifier and the New Layer dialog is accepted, then chosen again with Alt held and accepted
- **THEN** the dialog offered `Levels 1`, then `Levels 2`, and two Levels adjustment layers with those names are added, one history state each

#### Scenario: Cancelling the panel menu's dialog creates nothing [adj_panel_menu_cancel]

- **WHEN** the panel menu's Curves row is chosen and the New Layer dialog is cancelled
- **THEN** a dialog was shown and the layer and history counts are unchanged
