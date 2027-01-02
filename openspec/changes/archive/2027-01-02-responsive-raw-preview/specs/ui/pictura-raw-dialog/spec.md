## ADDED Requirements

### Requirement: Responsive Raw previews
The Raw and filter preview streams SHALL perform image development, picker reference rendering and histogram scans off the GUI thread and SHALL reject superseded results.

#### Scenario: Background delivery [raw_background_delivery]
- **WHEN** a filter edit or Raw open requests a preview and grayscale color reference
- **THEN** the GUI returns before rendering and applies only matching results

#### Scenario: Cancel superseded work [raw_latest_request]
- **WHEN** edits arrive while an older job is developing
- **THEN** obsolete queued work is replaced, active computation can stop early and stale pixels never replace newer settings

#### Scenario: Progressive editing [raw_progressive_drag]
- **WHEN** a control is dragged then released at high zoom
- **THEN** a coarse preview can update during the drag and normal quality and visible detail resume on release without a fixed debounce

#### Scenario: Histogram delivery [raw_async_histogram]
- **WHEN** a preview frame completes with the picker active
- **THEN** the worker supplies matching RGB and luminance bins and the active picker retains priority

#### Scenario: Source ownership [raw_preview_lifetime]
- **WHEN** a comparison changes, a source is replaced or a pane is destroyed while rendering
- **THEN** before and after remain isolated and retired jobs cannot update the new source or a destroyed widget
