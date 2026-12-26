## ADDED Requirements

### Requirement: Match Color layout and source feedback

Match Color SHALL identify its destination, nest Image Options inside Destination Image, place Image Statistics below it and put OK, Cancel and Preview on the right. It SHALL show the image supplying statistics and enable selection controls only when applicable.

#### Scenario: Inspect and resize Match Color
- **WHEN** a user opens Match Color and enlarges the dialog
- **THEN** the target shows document, layer, mode and depth, each numeric field stays above its slider and the action column stays to the right

#### Scenario: Switch statistics sources
- **WHEN** a user switches from None to another document, chooses a layer and returns to None
- **THEN** the thumbnail follows the source, Layer shows the disabled target layer for None and selection controls follow the available selections
