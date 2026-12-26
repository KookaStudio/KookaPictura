## MODIFIED Requirements

### Requirement: View zoom presets

`View > 200%` SHALL set the active canvas zoom to 200%. `View > Print Size` SHALL
map one image inch to one physical screen inch within the canvas zoom limits.
It SHALL divide the current canvas screen's physical DPI in widget coordinates
by document PPI, using logical DPI only if physical DPI is invalid. If no
usable density or resolution exists, it SHALL leave the view unchanged.
Both commands SHALL be non-checkable, SHALL apply
to the active canvas only, and SHALL be disabled without a document. They SHALL
match the Zoom tool context menu's 200% and Print Size behavior.

#### Scenario: 200% sets the zoom [vm_zoom_200]

- **WHEN** the active canvas is at 50% and View > 200% is dispatched
- **THEN** the canvas zoom becomes 2.0

#### Scenario: Print Size uses the document resolution [vm_print_size]

- **WHEN** View > Print Size is dispatched on 72 ppi and 300 ppi documents
- **THEN** the zoom becomes the screen physical DPI in widget units divided by 72 and 300 respectively

#### Scenario: Zoom presets need a document [vm_zoom_no_document]

- **WHEN** no document is open
- **THEN** both commands are disabled and dispatch leaves the application unchanged

#### Scenario: Print Size handles invalid measurements [vm_print_invalid]

- **WHEN** physical DPI is unavailable and logical DPI is valid
- **THEN** Print Size estimates zoom using logical DPI
- **AND** if both densities are unusable or the document resolution is invalid the view stays unchanged
