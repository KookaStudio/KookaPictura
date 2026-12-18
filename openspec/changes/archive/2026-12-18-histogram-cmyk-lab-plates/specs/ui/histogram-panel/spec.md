## MODIFIED Requirements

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
