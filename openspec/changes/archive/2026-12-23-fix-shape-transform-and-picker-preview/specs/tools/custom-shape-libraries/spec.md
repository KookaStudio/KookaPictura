## ADDED Requirements

### Requirement: The resize grip resizes the picker window

The Custom Shape picker's popup SHALL resize with its browsing area. Its visible contents and resize grip SHALL stay inside the popup and screen boundary.

#### Scenario: The picker stays usable after resizing and reopening [csl_picker_window_resize]

- **WHEN** the user drags the grip to enlarge the popup, reopens it, and then drags the grip back inward
- **THEN** the popup SHALL retain the chosen size when reopened and resize down with its contents, keeping the grip reachable
