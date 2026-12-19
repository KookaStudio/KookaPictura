## ADDED Requirements

### Requirement: Histogram adjustment preview

While an adjustment dialog previews with Preview on, or while the Properties
panel is editing an adjustment layer before the gesture commits, the Histogram
panel SHALL draw the original and adjusted histograms together in every view,
for the selected channel and for the All Channels plots. The original histogram
SHALL show the pixels before the preview and the adjusted histogram the
previewed pixels. The statistics block SHALL describe the adjusted histogram.
A commit SHALL leave only the adjusted histogram; cancelling the dialog, turning
Preview off, or cancelling the Properties edit SHALL remove the adjusted
overlay and leave only the original histogram.

#### Scenario: Adjustment dialog previews both histograms [hist_adjustment_preview]

- **WHEN** an adjustment dialog with Preview on changes a pixel layer's pixels
- **THEN** the Histogram panel draws the original histogram at the pre-dialog levels and the adjusted histogram at the previewed levels

#### Scenario: Cancelling an adjustment restores the original [hist_adjustment_preview_cancel]

- **WHEN** the adjustment dialog is cancelled, or Preview is turned off
- **THEN** the adjusted overlay disappears and the Histogram panel draws only the original histogram

#### Scenario: Properties panel editing shows both histograms [hist_properties_preview]

- **WHEN** the Properties panel edits an adjustment layer and the gesture is still in progress
- **THEN** the Histogram panel draws the original histogram from before the gesture and the adjusted histogram from the edited layer

#### Scenario: Committing or cancelling a Properties edit ends the pair [hist_properties_preview_end]

- **WHEN** the Properties panel edit commits, or is cancelled with Escape
- **THEN** a commit leaves only the adjusted histogram and a cancel leaves only the original histogram
