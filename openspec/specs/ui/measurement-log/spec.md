# ui/measurement-log Specification

## Purpose
Record calibrated Ruler, Count, and selection measurements in Extended and organize, select, and export the recorded data across the current application session.

## Requirements

### Requirement: Measurement Log availability and input

Extended SHALL provide a Window > Panels > Measurement Log toggle and an Image > Analysis > Record Measurements command. The panel SHALL provide the same recording action. Standard SHALL omit the panel and both measurement commands. The record action SHALL refuse empty input without adding a row. A valid Ruler line or active Count group with marks SHALL be used with its corresponding tool active. With other tools active a nonempty selection SHALL be used.

#### Scenario: Measurement Log entry points respect edition [ml_edition]

- **WHEN** Window > Panels and Image > Analysis are inspected in Standard and Extended
- **THEN** the panel and analysis actions are absent in Standard and usable in Extended

#### Scenario: Empty input adds nothing [ml_empty]

- **WHEN** recording is attempted without a document or a suitable line, count, or selection
- **THEN** no row is added

### Requirement: Measurements are recorded as session rows

The log SHALL retain its records across document switches and closing source documents in the application session. Rows SHALL retain the label, document, source, date and time, and active scale as record metadata. Each row SHALL display and export only the Common and source-specific cells selected at recording time. Default scale SHALL be 1 px to 1 px. Subsequent document edits, clearing on-image counts, calibration changes, and document undo SHALL leave existing records unchanged. Recording SHALL leave the pixels, Count groups, Ruler and document history alone. A Ruler record SHALL include its measured length, angle and count of arms when selected. A Count record SHALL use the active group's count when the Count data point is selected.

#### Scenario: A calibrated Ruler records a length and its original scale [ml_ruler]

- **WHEN** a 50 px ruler line is recorded using a 50 px-to-1 µm scale, then the active scale changes and a second document is opened
- **THEN** the first record remains and has length 1, unit µm, and scale factor 50

#### Scenario: Count records survive clearing marks [ml_count]

- **WHEN** the current Count group is recorded and then cleared
- **THEN** the recorded count still equals the total shown before clearing and the recording itself adds no document history state

### Requirement: Selection data points and regions

With selected data points the log SHALL record Count, Area, Perimeter, Circularity, Width, Height, Gray Value statistics, Histogram, and Integrated Density for selections. Use calibrated length and square units for distances and area. In the selection geometry, pixels with positive coverage SHALL connect through shared edges, coverage SHALL determine area, and raster boundary edges SHALL determine perimeter. More than one region SHALL produce a cumulative row followed by a row for each component in top-to-bottom, left-to-right start order. Each component SHALL carry a unique label combining the measurement number and its one-based Feature number. Circularity SHALL be 4π times area divided by perimeter squared, with a blank value for components with fewer than two selected pixels or no perimeter. For pixel statistics, each positive-coverage pixel SHALL contribute once to its channel histogram. Gray Value SHALL use sRGB composite samples and rounded luminance `0.2126 R + 0.7152 G + 0.0722 B`; its mean and median SHALL weight each sample by coverage, and min/max SHALL use the positively covered samples. The 8-bit luminance SHALL scale to 0–32,768 for 16-bit documents and 0–10 for 32-bit documents. Integrated Density SHALL be the calibrated area times the recorded grayscale mean. The system SHALL bound an analysis to 4,096 final components and 16,384 simultaneously retained working labels. Merged labels SHALL become reusable. An analysis exceeding either bound SHALL report which limit it reached and append nothing.

#### Scenario: Disjoint and soft selections produce cumulative and region rows [ml_selection]

- **WHEN** a selection has separate components, including a partially covered pixel
- **THEN** one cumulative row and one row per component appear with the expected area, connected-region count, perimeter and bounds, unique Feature labels, and blank circularity for the one-pixel feature

#### Scenario: Pixel statistics are recorded for the selected regions [ml_statistics]

- **WHEN** one opaque-selected grayscale value 100 and one value 200 selected at coverage 128 are recorded with unity scale
- **THEN** the area is 383/255 square pixels, grayscale mean is 51100/383, median and minimum are 100, maximum is 200, and integrated density is 51100/255; both histogram bins count one in each RGB channel

#### Scenario: An oversized component set is refused [ml_limit]

- **WHEN** a selection exceeds the final component count or working-label limit
- **THEN** recording reports a failure and leaves the existing rows intact

### Requirement: Data-point selection and presets

Image > Analysis > Select Data Points SHALL provide a Custom dialog for Common, Ruler, Count and Selection data points. All points SHALL be selected by default. Users SHALL be able to save, update, choose and delete named presets. Presets SHALL be available in later sessions. Each source SHALL record selected Common points and its own selected data points. If no selected source-specific points match the current measurement, recording SHALL ask the user to choose points and leave the log unchanged.

#### Scenario: A custom preset controls only subsequent records [ml_points]

- **WHEN** a data-point preset is created, applied, updated and deleted, a Common point is deselected before a recording, and a Count measurement is attempted with its point disabled
- **THEN** the preset changes are retained, the deselected Common point has no display or export value in the new row, the failed recording asks for matching points, and previous rows retain their values and scale

### Requirement: The displayed table supports selection, sort and deletion

The log table SHALL support selecting multiple rows and columns, Select All and Select None, moving and resizing columns, ascending and descending sorting, and deletion of selected rows or columns. Selection and sorting SHALL apply to displayed records without changing the document. Deleting a column SHALL remove it from the table and future export projections.

#### Scenario: Ordered columns and selected rows can be managed [ml_table]

- **WHEN** the user reorders a column, sorts numeric records in both directions, and deletes selected rows and a selected column
- **THEN** the table reflects the new order and removals and no document history state changes

### Requirement: Export uses the visible log projection

The panel toolbar, fly-out, or context-menu Export action SHALL ask where to save selected rows. It SHALL preserve the table's sort order and the visual order of selected columns, or visible columns when there is no column selection. Cancel or zero selected rows SHALL leave the filesystem untouched. TSV contents, histogram CSV placement and failure behavior SHALL follow `interop/measurement-log-export`.

#### Scenario: Selected visual rows and columns export [ml_export]

- **WHEN** the user selects a sorted subset of log rows, moves a column and exports with Histogram selected
- **THEN** the saved TSV follows the visual order, each histogram file corresponds to an exported row, and unrelated rows are absent

#### Scenario: Cancel and empty selection leave the destination untouched [ml_export_empty]

- **WHEN** there is no row selection or the save dialog is cancelled
- **THEN** no export file or histogram directory is created

### Requirement: Measurement Log uses a resizable workspace footer

In Extended, Measurement Log SHALL start in a resizable footer below the document canvas and within the side rails. Its tab and group SHALL use the regular workspace drag and docking routes, including side groups, rails, and columns. The footer SHALL support ordinary group drops and collapse when empty or when all its groups are hidden. The empty footer SHALL remain a drop target at the lower canvas edge. Window and Record Measurements SHALL use the tab's current workspace location. Docking placement SHALL persist in workspace and session layouts. Window > Panels > Measurement Log SHALL toggle it. A successful Record Measurements command SHALL reveal the footer when Auto Display Panel is enabled. Auto Display Panel SHALL default to enabled and persist across sessions. When disabled, recording SHALL retain the footer's visibility and still append measurements. The panel flyout SHALL close the footer. Temporarily hiding the panels SHALL hide the footer and restore its previous open state when panels return. Footer visibility and height SHALL persist across sessions. A legacy layout without a footer placement SHALL use the footer for Measurement Log, preserving its previously requested visibility.

#### Scenario: Commands open and close the Measurement Log footer [ml_footer_commands]

- **WHEN** a user opens Measurement Log from the Window menu, closes it from its flyout, and records a measurement
- **THEN** the same table is hosted beneath the canvas, resizes independently of the side rails, and reopens with its recorded rows

#### Scenario: Footer placement survives panel hide and session restore [ml_footer_session]

- **WHEN** the user resizes an open footer, temporarily hides panels and restores them, then reopens the application or restores an older layout
- **THEN** session restore keeps the footer's requested open state and height, and an older visible side-rail log restores below the canvas

#### Scenario: Auto Display controls successful recording reveal [ml_panel_auto]

- **WHEN** a user disables Auto Display, closes the footer, records a measurement, and then restores the saved session setting
- **THEN** recording adds a row without opening the footer, the Window command still opens it, and Auto Display stays disabled until explicitly reenabled

#### Scenario: Measurement Log uses shared docking routes [ml_panel_dock]

- **WHEN** a user drags the default footer tab into a side group or rail and later docks its group at the lower canvas edge
- **THEN** the panel uses the same group membership and drop behavior as the other workspace panels, the empty footer collapses, and the same log returns beneath the canvas

#### Scenario: Measurement Log restores its last docked placement [ml_panel_dock_restore]

- **WHEN** a user saves a workspace with Measurement Log docked on the side, closes the panel, and restores the session layout
- **THEN** Window and Record Measurements reveal the existing docked tab at the saved side location and a fresh layout defaults to the bottom

### Requirement: Measurement Log exposes its panel commands and toolbar

The Measurement Log flyout SHALL list Set Measurement Scale, Select Data Points, and Record Measurements in its first group. Scale and data points SHALL expose the same choices and active settings as Image > Analysis. A second group SHALL list Select All, Deselect All, Export Selected, and Delete Selected in that order. The upper-right toolbar SHALL offer the same four table operations as icon buttons. The third menu group SHALL expose the checked Auto Display Panel option, followed by Close and Close Tab Group in the final group. Selection and export SHALL use the existing table projection.

#### Scenario: Measurement Log menu shares Analysis choices [ml_panel_menu]

- **WHEN** a user opens the panel flyout and uses its scale and data-point submenus
- **THEN** the commands are grouped in order and the controls operate on the same scale, available presets, and active settings as Image > Analysis

#### Scenario: Toolbar and flyout share table operations [ml_panel_actions]

- **WHEN** a user selects all rows using an icon button, deselects them using the flyout, and exports or deletes selected measurements
- **THEN** both entry points share selection state and the export and deletion operations retain the existing table behavior
