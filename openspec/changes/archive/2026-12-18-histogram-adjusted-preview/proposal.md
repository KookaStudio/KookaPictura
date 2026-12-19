# Proposal

## Why

The Histogram panel still draws only the current pixels while a color or tonal
adjustment previews. `docs/02-ui-ux/panels/histogram-panel.md` (PAN-015,
acceptance criterion 8) requires the panel to draw the original and adjusted
histograms together when Preview is on in an adjustment dialog or while the
Properties panel edits an adjustment layer, and to revert on cancel. Issue #515
left this overlay out of scope; issue #1890 closes it.

## What Changes

- **Original and adjusted pair.** While an adjustment dialog previews with
  Preview on, or while the Properties panel is editing an adjustment layer
  before its gesture commits, the Histogram panel draws the original histogram
  behind the adjusted one for every view, channel, and All Channels plot.
- **Preview data.** The histogram bridge reads the pre-preview document
  alongside the live document and returns both sets of bins. The adjusted
  statistics remain the statistics block's read-out.
- **Revert.** Cancelling the dialog, turning Preview off, or cancelling the
  Properties edit removes the adjusted overlay and restores the single original
  histogram. Committing leaves the single adjusted histogram.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/histogram-panel`: adds the adjustment-preview requirement from PAN-015.

## Impact

- Rust: `cxxqt_object/image_adjust/histogram/` computes and encodes an optional
  original bin set beside the adjusted bins, using the adjustment dialog's
  filter-preview baseline and the Properties panel's display-preview layers.
- C++: `panels/histogram_panel.{h,cpp}` reads the pair and overlays the original
  series behind the adjusted ones; `panels/histogram_view.{h,cpp}` draws
  background series without additive blending.
- Trackers: PARITY P-PAN-08, ROADMAP #1890, and parity gap PAN-7.
