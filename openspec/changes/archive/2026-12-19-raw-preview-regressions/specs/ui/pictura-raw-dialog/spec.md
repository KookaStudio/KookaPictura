## ADDED Requirements

### Requirement: Raw gestures use the displayed geometry

The dialog SHALL derive the Straighten correction from the drawn reference line and interpret a subsequent crop against the visible crop. Committed document adjustments SHALL keep local edits in register with the transformed preview. Reopening or confirming a Camera Raw Smart Filter SHALL retain the existing canvas geometry unless a new geometry edit is requested.

#### Scenario: Straighten follows the reference line [raw_straighten_reference]

- **WHEN** a horizontal or slanted reference line is dragged in the preview
- **THEN** the horizontal line produces no rotation and the slanted line produces a correction that levels it

#### Scenario: A second crop selects the displayed region [raw_crop_composition]

- **WHEN** the user drags a second crop on a preview showing the first crop
- **THEN** the result selects the traced subregion inside the first crop

#### Scenario: Document apply preserves local edit placement [raw_local_geometry_alignment]

- **WHEN** a local brush adjustment is made on a rotated and cropped preview and applied to a raster layer
- **THEN** the committed document shows it in the same part of the image

#### Scenario: Reopening a Smart Filter preserves committed canvas geometry [raw_filter_geometry_once]

- **WHEN** a Camera Raw Smart Filter with committed canvas geometry is opened and confirmed again
- **THEN** the canvas keeps the existing dimensions and orientation
