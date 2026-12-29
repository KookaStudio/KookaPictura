# ui/histogram-panel Specification

## Purpose
The Histogram panel's views, channel and Source menus, statistics, cache state and uncached refresh, and its 16-bit and 32-bit bins.

## Requirements

### Requirement: Histogram view modes

The Histogram panel SHALL offer Compact View, Expanded View, and All Channels
View from its panel menu. It SHALL open in Compact View, which shows only the
histogram with no controls or statistics. Expanded View SHALL add the Channel
menu, the Source menu, the Uncached Refresh button, the Cached Data Warning, and
the statistics block. All Channels View SHALL add the same controls plus one
histogram per color channel below the topmost histogram. The panel SHALL keep
the selected channel and its color setting when switching back to Compact View.

#### Scenario: Compact View is the default [hist_compact_default]

- **WHEN** the Histogram panel is shown for the first time with an RGB document open
- **THEN** it is in Compact View, draws one histogram, and shows no channel menu, source menu, refresh button, or statistics

#### Scenario: Expanded View shows the controls [hist_expanded_controls]

- **WHEN** the user chooses Expanded View from the panel menu
- **THEN** the Channel menu, Uncached Refresh button, and statistics block are shown above and below the single histogram

#### Scenario: All Channels View stacks the color channels [hist_all_channels_view]

- **WHEN** the user chooses All Channels View on an RGB document with an alpha channel
- **THEN** the panel draws the topmost histogram followed by red, green, and blue histograms, and draws no alpha histogram

#### Scenario: Compact View keeps the channel [hist_channel_kept_in_compact]

- **WHEN** the user picks Green in Expanded View and then returns to Compact View
- **THEN** the Compact histogram plots the green channel

### Requirement: Histogram channel menu

The Channel menu SHALL list, for an RGB document, RGB, Red, Green, Blue,
Luminosity, and Colors. For a CMYK document it SHALL list Composite, Cyan,
Magenta, Yellow, Black, Luminosity, and Colors. For a Lab document it SHALL
list Lightness, a, and b. For a grayscale document it SHALL list Gray. Each
list SHALL be followed by the document's alpha and spot channels. On first
entering Expanded or All Channels View, the menu SHALL select Colors for an RGB
or CMYK document, Lightness for a Lab document, and Gray for a grayscale
document. RGB SHALL plot the sum of the red, green, and blue distributions, and
CMYK Composite SHALL plot the sum of the cyan, magenta, yellow, and black
plates. Colors SHALL overlay the color channels in their hues (three for RGB,
four for CMYK). Luminosity SHALL plot the Rec. 601 luma distribution. A
converted CMYK or Lab document SHALL bin its source-mode plates rather than its
RGB working planes. In All Channels View the menu SHALL drive only the topmost
histogram, and the per-channel plots SHALL be four for CMYK, three for RGB or
Lab, and one for Gray.

#### Scenario: RGB document entries [hist_rgb_channels]

- **WHEN** Expanded View is entered on an 8-bit RGB document
- **THEN** the Channel menu lists RGB, Red, Green, Blue, Luminosity, and Colors, and Colors is selected

#### Scenario: Grayscale document entries [hist_gray_channels]

- **WHEN** Expanded View is entered on a grayscale document
- **THEN** the Channel menu lists Gray, does not list Luminosity or Colors, and Gray is selected

#### Scenario: CMYK document entries [hist_cmyk_channels]

- **WHEN** Expanded View is entered on a converted CMYK document
- **THEN** the Channel menu lists Composite, Cyan, Magenta, Yellow, Black, Luminosity, and Colors, Colors is selected, and All Channels View shows four color-channel plots

#### Scenario: Lab document entries [hist_lab_channels]

- **WHEN** Expanded View is entered on a converted Lab document
- **THEN** the Channel menu lists Lightness, a, and b, does not list Luminosity or Colors, Lightness is selected, and All Channels View shows three color-channel plots

#### Scenario: Source-mode plates are binned [hist_source_mode_plates]

- **WHEN** a converted CMYK or Lab document is read by the histogram bridge with known source-mode planes
- **THEN** its plate histograms count the source-mode plane values rather than the RGB working values

#### Scenario: Luminosity follows luma [hist_luminosity]

- **WHEN** Luminosity is selected on a document filled with RGB (200, 100, 50)
- **THEN** every counted pixel falls in the bin of `rec601_luma(200, 100, 50)`

#### Scenario: An alpha channel can be plotted [hist_alpha_selectable]

- **WHEN** the user selects the document's alpha channel in Expanded View
- **THEN** the histogram plots that channel's values

#### Scenario: All Channels menu drives the topmost histogram [hist_all_channels_topmost]

- **WHEN** the user selects Red in All Channels View
- **THEN** only the topmost histogram changes to red, and the per-channel histograms below it are unchanged

### Requirement: Show Channels In Color

The panel menu SHALL offer Show Channels In Color, off by default. When it is on,
a single-channel histogram SHALL be drawn in that channel's hue, and every
All Channels View per-channel histogram SHALL be drawn in its hue. When it is
off, a single channel SHALL be drawn in the neutral foreground color. Colors
SHALL always be drawn in color. The setting SHALL persist across view changes.

#### Scenario: Channel color persists in Compact View [hist_channel_in_color]

- **WHEN** the user turns on Show Channels In Color with Red selected and switches to Compact View
- **THEN** the Compact histogram is drawn in the red hue, and with the setting off it is drawn in the neutral color

### Requirement: Histogram statistics

In Expanded and All Channels View, the statistics block SHALL show Mean,
Std Dev, Median, Pixels, Level, Count, Percentile, and Cache Level for the
topmost histogram's channel. The Show Statistics panel-menu entry SHALL toggle
the block, and it SHALL be on by default. Mean, Std Dev, Median, and Pixels
SHALL describe the whole channel on the 0–255 scale. Level and Count SHALL
describe the level under the pointer. Percentile SHALL be the percentage of
pixels at or below that level. Dragging across the histogram SHALL select an
inclusive range, normalized when dragged right to left, for which Level shows
both ends, Count the pixels in the range, and Percentile the range's share of
pixels. With an empty histogram, every statistic SHALL be zero and no value
SHALL be non-finite.

#### Scenario: Whole-channel statistics [hist_stats_values]

- **WHEN** a document has half its pixels at level 0 and half at level 200, and Gray or RGB is shown
- **THEN** Mean reads 100.00, Std Dev reads 100.00, Median reads 0 (the lowest level whose cumulative count reaches half), and Pixels equals the counted pixel total

#### Scenario: Hovering a level [hist_hover_level]

- **WHEN** the pointer rests over level 200 in that histogram
- **THEN** Level reads 200, Count reads the pixels at 200, and Percentile reads 100.00

#### Scenario: Dragging a range [hist_range_drag]

- **WHEN** the user drags from level 220 to level 10
- **THEN** Level reads 10…220, Count reads the pixels at levels 10 through 220, and Percentile reads their share of all pixels

#### Scenario: A range outlives an edit but not the document [hist_range_document_scope]

- **WHEN** a range is dragged, the document is edited, and then another document becomes active
- **THEN** the range stays and its Count and Percentile follow the new bins after the edit, and Level, Count, and Percentile are blank for the other document

#### Scenario: Toggling statistics [hist_stats_toggle]

- **WHEN** the user unchecks Show Statistics in Expanded View
- **THEN** the statistics block is hidden while the controls stay visible, and checking it again shows it

#### Scenario: Statistics on an empty histogram [hist_stats_empty]

- **WHEN** the statistics are computed for a fully transparent layer
- **THEN** every statistic is zero and finite

### Requirement: Histogram Source menu

In Expanded and All Channels View, the Source menu SHALL offer Entire Image,
Selected Layer, and Adjustment Composite, with Entire Image as the default. It
SHALL be hidden for a document with at most one layer. Entire Image SHALL plot
the document composite. Selected Layer SHALL plot the active layer's own pixels
with its mask applied, skipping transparent pixels. Adjustment Composite SHALL
plot the active adjustment layer composited over the layers below it, within its
isolation boundary, and SHALL be disabled unless the active layer is an
adjustment layer. When the active layer stops supporting the chosen source, the
menu SHALL fall back to Entire Image.

#### Scenario: Single-layer document hides the menu [hist_source_hidden_single]

- **WHEN** Expanded View is shown on a document with one layer
- **THEN** the Source menu is not visible, and it becomes visible once a second layer is added

#### Scenario: Selected Layer plots that layer [hist_source_layer]

- **WHEN** a black layer sits above a white background, the background is the active layer, and Selected Layer is chosen
- **THEN** every counted pixel is at level 255, while Entire Image counts them at level 0

#### Scenario: Adjustment Composite includes the layers below [hist_source_adjustment]

- **WHEN** an Invert adjustment layer is active over a white background beneath an unrelated top layer, and Adjustment Composite is chosen
- **THEN** every counted pixel is at level 0, and the top layer does not contribute

#### Scenario: The source follows the Layers panel selection [hist_source_follows_selection]

- **WHEN** Selected Layer or Adjustment Composite is chosen and another layer is selected in the Layers panel, with no document edit
- **THEN** Selected Layer re-reads the newly active layer, and Adjustment Composite on a pixel layer is disabled and the menu falls back to Entire Image

#### Scenario: Compact View reads the Entire Image [hist_compact_entire_image]

- **WHEN** Selected Layer is chosen in Expanded View and the panel switches to Compact View
- **THEN** the plot is re-read from the Entire Image at once, and the Selected Layer choice returns with Expanded View

### Requirement: Histogram cache and uncached refresh

An automatic histogram refresh SHALL read a cached level, never deeper than the
Performance preference's Cache Levels minus one view-pyramid levels. Cache level
`k` SHALL be view-pyramid level `k − 1`, each level averaging 2×2 blocks of the
one below. Cache Level SHALL report the level used and SHALL NOT exceed the
preference. The Cached Data Warning SHALL be visible exactly when Cache Level is
above 1. An uncached refresh SHALL be started by the Uncached Refresh button,
the Cached Data Warning, a double-click on the histogram, or the panel menu's
Uncached Refresh. It SHALL read level 0 at the document's native depth, set
Cache Level to 1, and hide the warning. Histogram computation SHALL run off the
GUI thread, and a newer refresh SHALL supersede an older one. A document change
after an uncached refresh SHALL return the panel to a cached read.

#### Scenario: Cache level respects the preference [hist_cache_level_bound]

- **WHEN** Cache Levels is 2 and the panel refreshes on a 1024×1024 document
- **THEN** Cache Level reads 2, the warning is visible, and the counted pixels equal the 512×512 level-1 size

#### Scenario: Each level has a quarter of the pixels [hist_cache_quarter]

- **WHEN** cached bins are computed at cache levels 1, 2, and 3 for a 64×64 document
- **THEN** the pixel totals are 4096, 1024, and 256

#### Scenario: Four paths refresh uncached [hist_uncached_paths]

- **WHEN** the histogram is cached and the user activates the Uncached Refresh button, the warning icon, a double-click on the plot, or the panel-menu entry, each from a fresh cached state
- **THEN** each path lands Cache Level 1, hides the warning, and counts every document pixel

#### Scenario: Refresh runs on a worker [hist_refresh_async]

- **WHEN** a refresh starts while the test delay holds the worker, and a second refresh starts before the first lands
- **THEN** the GUI thread returns at once, the first ticket yields nothing, and only the second result is displayed

#### Scenario: An edit returns to the cache [hist_edit_restores_warning]

- **WHEN** a large document's histogram was refreshed uncached and the document is then edited
- **THEN** the next automatic refresh reads a cached level again and shows the warning

### Requirement: High-depth histogram bins

An uncached refresh of a 16-bit document SHALL bin the native 16-bit samples
into 65,536 levels and SHALL compute Mean, Std Dev, and Median from them before
scaling to the 0–255 range. The plot SHALL reduce them to 256 display levels.
A 32-bit document SHALL map its scene samples through the document's 32-bit
preview exposure and gamma, clamp them to [0, 1], and bin them into 256 levels
*(approximation)*. A NaN sample SHALL count at level 0 and a positive infinite
sample at the top level, so no statistic is non-finite.

#### Scenario: Sixteen-bit statistics keep precision [hist_16bit_precision]

- **WHEN** a 16-bit document's samples are half 32768 and half 32769 and an uncached refresh runs
- **THEN** the levels are 65,536, Mean reads the 0–255 value of 32768.5 to two decimals, and both samples share one display level

#### Scenario: Thirty-two-bit samples follow the preview mapping [hist_32bit_mapping]

- **WHEN** a 32-bit document is binned uncached with exposure +1 and gamma 1
- **THEN** a scene value of 0.25 lands at the level of 0.5 after the preview mapping, and values above 1 after mapping land at level 255

#### Scenario: Non-finite scene values stay bounded [hist_32bit_nonfinite]

- **WHEN** 32-bit samples include NaN and positive infinity
- **THEN** NaN counts at level 0, infinity at level 255, and every statistic is finite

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

### Requirement: Histogram plots are legible in every theme

The Histogram panel SHALL draw every color channel and every neutral plot with
a contrast of at least 3:1 against the plot background in every theme. Where
color channels overlap, the plot SHALL brighten on a dark background and darken
on a light one. During an adjustment preview the original histogram SHALL be
visible against the background and fainter than the adjusted histogram.

#### Scenario: Plots stand out in every theme [hist_theme_contrast]

- **WHEN** the Colors channel or a neutral single channel is plotted in each theme
- **THEN** every plotted channel has at least 3:1 contrast against the plot background

#### Scenario: The original stays visible in every theme [hist_theme_preview]

- **WHEN** an original and an adjusted histogram are drawn together in each theme
- **THEN** the original differs visibly from the background and has less contrast than the adjusted one
