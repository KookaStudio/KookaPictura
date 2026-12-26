## ADDED Requirements

### Requirement: The loading card fits the filename

The centered loading card SHALL display the literal filename and fit every wrapped line at its displayed width, including names with no word breaks. The phase, progress bar, percentage and Cancel button SHALL remain visible without overlap. A short filename SHALL occupy only one line.

#### Scenario: Filename wraps [lt_wrapped_name]

- **WHEN** a document opens with a filename that wraps at the loading card width
- **THEN** all lines are visible above the phase, bar, percentage and Cancel button without clipping or overlap

#### Scenario: Filename fits one line [lt_compact_name]

- **WHEN** a document opens with a short filename
- **THEN** the card stays compact with one line allocated to the name
