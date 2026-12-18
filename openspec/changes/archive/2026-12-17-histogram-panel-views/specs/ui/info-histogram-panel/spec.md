## MODIFIED Requirements

### Requirement: Histogram view
The system SHALL display a histogram of the active document in the Histogram
panel, with the views, channel menu, and statistics that `ui/histogram-panel`
specifies, and SHALL recompute it when the document changes.

#### Scenario: Channel selection
- **WHEN** the user selects a channel in the Histogram panel
- **THEN** the plotted distribution is for that channel

#### Scenario: Recompute on edit
- **WHEN** the document changes
- **THEN** the histogram is recomputed from the new composite

## ADDED Requirements

### Requirement: Tile-based panel sampling and cache-level histogram binning

The Info panel's pixel sampling SHALL read the requested current composite
sample through a region or cached tile rather than building a full-resolution
image or requiring a stored planar composite. An automatic Histogram refresh of
Entire Image SHALL read the tile-pyramid level chosen by the cache-level rule of
`ui/histogram-panel` and SHALL bin that level without further rescaling. The
binned pixel count is therefore bounded by the Cache Levels preference rather
than by a fixed size. Histogram refresh MUST NOT call `PictureView::image()` or
force a full-resolution image rebuild on the GUI thread. The Info panel SHALL
retain its current visual results.

#### Scenario: Sampling a large document performs no full composite

- **WHEN** a pixel is sampled in the Info panel on a 4000×4000 document whose display tiles are already current
- **THEN** the sample is read through the current composite region or tile and no full-document composite is run

#### Scenario: Histogram bins a cache level [hist_bins_cache_level]

- **WHEN** the Histogram panel refreshes on a 2048×1536 document with the default Cache Levels of 4
- **THEN** it bins the coarsest held pyramid level without rescaling, counts that level's pixels, and reports the level plus one as Cache Level

#### Scenario: Histogram refresh uses a tile level

- **WHEN** the Histogram panel refreshes after a region refresh
- **THEN** it reads a tile-pyramid level without calling `PictureView::image()` or rebuilding the full-resolution image

#### Scenario: A thin document bins its only level [hist_thin_level0]

- **WHEN** the Histogram panel refreshes on a 4096×2 document that has only level 0
- **THEN** it bins the 4096×2 level 0, reports Cache Level 1, and shows no Cached Data Warning

## REMOVED Requirements

### Requirement: Histogram All Channels

**Reason**: In CS6, All Channels is a view mode, and the red, green, and blue
overlay is the `Colors` channel entry. The panel now opens in Compact View
(`ui/histogram-panel`).

**Migration**: The overlay is the `Colors` entry of the Channel menu, selected
by default on entering Expanded or All Channels View and plotted in Compact View
until another channel is chosen. The All Channels View is in the panel menu.

### Requirement: Tile-based panel sampling and bounded histogram binning

**Reason**: CS6 bounds the histogram by its cache level, not by a fixed size.
The 512×512 rescale breaks the rule that each cache level has a quarter of the
pixels of the one below (`ui/histogram-panel`).

**Migration**: Replaced by `Tile-based panel sampling and cache-level histogram
binning`. Its Info-panel half is unchanged.
