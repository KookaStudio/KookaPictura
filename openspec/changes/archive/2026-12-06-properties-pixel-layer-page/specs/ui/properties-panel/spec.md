## REMOVED Requirements

### Requirement: Empty Properties state

The `PropertiesPanel` SHALL show the text "No Properties" when there is no open
document, when there is no active layer, or when the active layer is not an
adjustment layer. `refresh` SHALL recompute this state from the current view.

#### Scenario: A plain document shows no properties [pp_empty_plain]

- **WHEN** a document with only a pixel layer is open and no adjustment layer is
  active
- **THEN** `refresh` sets the panel's message to "No Properties"

#### Scenario: No document shows no properties [pp_empty_none]

- **WHEN** the panel has no view or the view has no document
- **THEN** the panel's message is "No Properties"

## ADDED Requirements

### Requirement: Layer page selection

The `PropertiesPanel` SHALL show the text "No Properties" when there is no open
document or when there is no active layer. With a document and an active layer
it SHALL show that layer's page: the pixel-layer page for a pixel or background
layer (`ui/properties-panel-pixel-layer`), the read-only summary for any other
non-adjustment layer, and the adjustment controls for an adjustment layer
(`ui/properties-panel-editing`). `refresh` SHALL recompute this state from the
current view.

#### Scenario: No document shows no properties [pp_no_document]

- **WHEN** the panel has no view or the view has no document
- **THEN** the panel's message is "No Properties"

#### Scenario: A pixel layer shows its page [pp_pixel_page]

- **WHEN** a document with an active pixel layer is shown in the panel
- **THEN** the panel's message is "Pixel Layer" and the pixel-layer page is
  shown

#### Scenario: A non-pixel layer shows the summary [pp_summary_page]

- **WHEN** a group layer is active in the panel
- **THEN** the read-only summary is shown instead of the pixel-layer page
