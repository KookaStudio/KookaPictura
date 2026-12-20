## ADDED Requirements

### Requirement: Raw import uses a native-pixel preview pyramid

The Raw import dialog SHALL zoom and position the preview in developed photo coordinates. It SHALL retain the coarse image while finer detail is developed off the UI thread, sample the visible viewport at the appropriate resolution, and discard results from superseded settings. The Raw zoom control SHALL support fit, anchored zoom, and a maximum of 3200%.

#### Scenario: Zoom reveals native Raw detail [raw_preview_native_detail]

- **WHEN** a large DNG is opened and zoomed beyond 400%
- **THEN** the selected zoom scales the developed photo's native dimensions and a viewport-sized fine sample replaces the coarse stand-in

#### Scenario: A late preview result cannot replace current settings [raw_preview_generation]

- **WHEN** a detail request is superseded by different settings before its result is accepted
- **THEN** the pane retains the current settings and accepts detail only from the current request

#### Scenario: Detail is read from the developed mip level [raw_preview_level_crops]

- **WHEN** the worker prepares a native preview level and the pane requests a bounded crop
- **THEN** the crop contains the corresponding native developed pixels
