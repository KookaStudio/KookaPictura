# ui/properties-panel Specification

## Purpose
The Properties panel: it identifies the active layer and, for an adjustment
layer, hosts the descriptor-driven controls that edit it
(`ui/properties-panel-editing`); a pixel or background layer shows the
pixel-layer page (`ui/properties-panel-pixel-layer`); any other layer shows a
read-only summary.

## Requirements

### Requirement: Active adjustment layer is named

When the active layer is an adjustment layer, `PropertiesPanel::refresh` SHALL
name that layer read-only. The active row SHALL be found by scanning the layer
rows and matching `layer_row_path` against `active_layer_path`.

#### Scenario: An active adjustment is named [pp_adjustment_named]

- **WHEN** an adjustment layer is added, made active, and the panel is refreshed
- **THEN** the panel's message contains that adjustment layer's name

### Requirement: Properties panel edits the active adjustment layer

The `PropertiesPanel` SHALL build the active adjustment layer's controls from
its descriptor, apply edits to the canvas live, and record one "Modify `Title`
Layer" state per gesture; the parameter model and edit session are specified in
`ui/properties-panel-editing`.

#### Scenario: The panel edits the active adjustment [pp_edits]

- **WHEN** the panel shows an active adjustment layer
- **THEN** it exposes live-editable controls and records one history state per gesture

#### Scenario: The suite is registered [pp_contract_suite]

- **WHEN** the app tests are built and run
- **THEN** `tst_properties_panel` is one of the registered Qt Test suites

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
