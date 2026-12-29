## Why

The Pictura Raw histogram is a blank box in the Light theme and almost blank in Sand and Flamingo (#2049). Its channels are added to the plot background, and adding light to a near-white background leaves it white. The Histogram panel draws the same way and has the same fault.

## What Changes

- On a light plot background, draw the channels with a multiplying blend, so overlaps darken toward black.
- On a light plot background, darken any channel colour that would fall below 3:1 contrast.
- Leave the dark themes and the Threshold histogram as they are.

## Capabilities

### Modified Capabilities

- `ui/histogram-panel`: adds a requirement for legible plots in every theme.
- `ui/pictura-raw-dialog`: adds a requirement for a legible histogram in every theme.

## Impact

`crates/pictura-app/cpp/panels/histogram_view.cpp`, and the contrast helpers in `image_view_lasso_outline.cpp`, which move to a shared header. Bins, statistics and stored settings do not change.
