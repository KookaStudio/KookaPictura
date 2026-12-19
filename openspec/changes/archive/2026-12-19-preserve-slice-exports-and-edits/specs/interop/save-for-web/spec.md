## ADDED Requirements

### Requirement: Multi-slice edits preserve independent options

Changing an individual optimization control SHALL update its field in each selected optimization record without replacing unrelated options. Palette edits SHALL operate once on each selected indexed record using its own image data. Linked slices and auto slices SHALL continue sharing their optimization records.

#### Scenario: An ordinary control preserves other slice options [sfw_keep_slice_options]
- **WHEN** a JPEG slice and a PNG-24 slice are selected together and JPEG quality changes
- **THEN** the JPEG uses the new quality and the PNG-24 retains its format and PNG-specific options

#### Scenario: A palette is applied to multiple selected slices [sfw_edit_selected_palettes]
- **WHEN** two independent indexed slices are selected together and a color table is loaded or edited
- **THEN** both selected slices use the palette edit when exported and retain their independent image encodings
