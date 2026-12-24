## ADDED Requirements

### Requirement: PDF Presentation dialog controls

The PDF Presentation dialog SHALL place Source Files beside Output Options and Presentation Options. Output Options SHALL offer exclusive Multi-Page Document and Presentation radio choices. The dialog SHALL expose Save and Cancel and SHALL disable Save while its source list is empty.

#### Scenario: PDF Presentation layout and Save availability [pdf_layout_save]
- **WHEN** the dialog opens and the user adds or removes sources
- **THEN** the source group appears beside the two options groups, the two modes are exclusive, and Save is available while source rows exist

#### Scenario: Edit presentation source order [pdf_layout_edit_sources]
- **WHEN** the user duplicates or removes selected rows, sorts by name, or reorders the rows by dragging or using the move buttons
- **THEN** the export source list reflects the visible row order and retains the remaining duplicate rows

#### Scenario: Toggle open presentation sources [pdf_layout_open_files]
- **WHEN** the user checks and clears Add Open Files with both disk files and open views available
- **THEN** checking adds the open views as live sources, and clearing removes those rows, including their duplicates, while retaining disk sources
