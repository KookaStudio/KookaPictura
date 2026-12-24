# tools/healing-brushes Specification

## Purpose
The Healing engine: the Spot Healing Brush, Healing Brush, and Patch sampling.

## Requirements

### Requirement: Healing engine

`pictura_paint::healing` SHALL rebuild a region of an RGBA image from the
pixels around it or from an offset source. `heal_region` SHALL fill the region
marked by a coverage mask using one of the three Spot Healing types:

- **Proximity Match** SHALL search the area around the hole for a source
  offset. The chosen offset's surroundings SHALL best match the hole's
  surroundings, and its interior SHALL be closest to a smooth fill. The source
  SHALL NOT overlap the hole. The engine SHALL transplant that source with a
  Poisson solve, holding the destination as the boundary. With no source inside
  the image, it SHALL fall back to a Laplace solve with the surrounding ring as
  a fixed boundary.
- **Create Texture** SHALL use the Laplace base plus noise matched to the ring's
  roughness.
- **Content-Aware** SHALL use patch synthesis.

For Proximity Match and Create Texture, the rebuilt hole SHALL extend a margin
past the fully covered brush core. The margin SHALL be sized from the core's
thickness, at least 3 and at most 8 pixels. It SHALL fade out at its outer edge,
and the returned rectangle SHALL include it. A defect's soft rim just outside
the brush is therefore rebuilt and not used as the fill's boundary. Pixels
beyond the margin SHALL NOT change.

`clone_region` SHALL transplant a source offset's texture with a Poisson solve,
keeping the destination's lighting as the boundary. `Transfer::TextureOnly`
SHALL keep the destination's colour. A zero-area mask, a zero clone offset, or
a hole with no boundary SHALL be a no-op. The result SHALL be deterministic.
Adobe's metric is undocumented, so this is behavioural parity only.

#### Scenario: A blemish on a flat field disappears

- **WHEN** `heal_region` runs Proximity Match over a blemish on a flat field
- **THEN** every pixel under the mask returns to the field value

#### Scenario: Content-Aware carries an edge

- **WHEN** `heal_region` runs Content-Aware over a hole straddling a brightness step
- **THEN** the fill keeps the step instead of flattening it

#### Scenario: A brush the size of a dot removes the dot

- **WHEN** a single Spot Healing dab with a hard brush whose diameter equals an
  anti-aliased black dot's lands on the dot on a sky gradient, in Proximity Match
  or Create Texture
- **THEN** every pixel around the dot is within a small tolerance of the clean
  sky, and no grey remains

#### Scenario: A heal next to an edge leaves no trace

- **WHEN** Proximity Match heals a dot whose brush overlaps a high-contrast
  vertical edge
- **THEN** the edge is carried through the hole as a step on every row, not
  smeared into it

#### Scenario: Another defect is not used as the source

- **WHEN** Proximity Match heals one of two identical dots in a row on a sky
  gradient
- **THEN** the healed dot is within a small tolerance of the clean sky, and no
  copy of the other dot appears

#### Scenario: Pixels beyond the margin are untouched

- **WHEN** Proximity Match heals a fully covered square
- **THEN** pixels just past the margin keep their values, and the returned
  rectangle is the region grown by the margin

### Requirement: Healing gesture

`HealStroke` SHALL accumulate a brush coverage mask over one pixel layer
(`HealStroke::begin`), grow it per dab, and run the heal once on commit
(`HealStroke::commit`), refusing a non-raster layer, a group, an adjustment
layer, or a pixel-locked layer. A transparency lock SHALL preserve every
pixel's alpha.

#### Scenario: An empty gesture commits nothing

- **WHEN** `HealStroke::commit` runs with no dab placed
- **THEN** it returns `None` and the document is unchanged

### Requirement: Spot Healing Brush tool

The Spot Healing Brush SHALL rebuild the region under a click or drag from its
surroundings on release, using the options bar's Type (Proximity Match, Create
Texture, Content-Aware), and SHALL record exactly one "Spot Healing Brush"
history state. It SHALL refuse a locked or non-raster target. A single click
with a brush the size of a defect SHALL remove the defect. It SHALL NOT leave
grey in its place.

#### Scenario: Healing a blemish

- **WHEN** the `healing_tools` self-test clicks the Spot Healing Brush on a black blemish on white
- **THEN** one "Spot Healing Brush" state is recorded and the sampled pixel is near white

#### Scenario: A click with a dot-sized brush removes the dot

- **WHEN** the Spot Healing Brush, in Proximity Match with a brush the size of a
  black dot on a sky gradient, is clicked once on the dot
- **THEN** one "Spot Healing Brush" state is recorded and every pixel around the
  dot is close to the clean sky

### Requirement: Healing Brush tool

The Healing Brush SHALL require an Alt-click sample point before painting when Sampled source is selected and SHALL transplant the sampled source's texture with the destination's lighting, recording exactly one "Healing Brush" history state per stroke. Painting before a sample SHALL be refused with no history state. Pattern source SHALL not require a sample point.

#### Scenario: Sample then paint

- **WHEN** the `healing_tools` self-test paints before sampling and then Alt-clicks and paints
- **THEN** the first press records nothing and the second records one "Healing Brush" state

### Requirement: Healing brush options

The options bar SHALL expose Mode for both healing brushes, with Normal, Replace, Multiply, Screen, Darken, Lighten, Color and Luminosity. Healing Brush SHALL expose a Clone Source icon after the brush tip and a segmented Sampled / Pattern source, a pattern picker, Aligned, Use Legacy, Sample (Current Layer, Current And Below, All Layers), and Ignore Adjustment Layers for All Layers. Spot Healing SHALL expose Type (Proximity Match, Create Texture, Content-Aware), Use Legacy, and Sample All Layers. Both bars SHALL keep the tool preset, brush tip, Mode, then their tool-specific controls and sample controls in that order, with tooltips, and Use Legacy SHALL persist per tool. The chosen values SHALL affect subsequent strokes and remain independent of the other brush's options.

#### Scenario: Controls and state [healing_controls]
- **WHEN** the user changes each healing brush's options and switches between tools
- **THEN** each bar shows its applicable controls in order and retains their selected values, with Sampled / Pattern rendered as a segmented control and Use Legacy persisted per tool

### Requirement: Healing brush cursor and canvas brush popup

Both healing brushes SHALL use the brush-size circle cursor sized to the current brush instead of the default pointer, matching the other brush tools. Right-clicking the canvas SHALL open the shared brush popup in a compact form with live Size, Hardness, Spacing, Angle, Roundness, and Size pressure controls, plus a warning indicator when Pen Pressure is selected and tablet pressure is unavailable. The popup SHALL dismiss on Escape or on a press outside it, without consuming that press. Use Legacy SHALL be a persisted compatibility toggle; the current healing solver is the legacy solver, so toggling it SHALL NOT change pixels.

#### Scenario: Brush circle cursor [healing_cursor]
- **WHEN** either healing brush is active and the pointer moves over the canvas
- **THEN** the canvas hides the default pointer, draws the brush-size ring at the current size, and updates it when the brush size changes

#### Scenario: Right-click brush popup [healing_brush_popup]
- **WHEN** the user right-clicks the canvas with either healing brush and edits the popup's controls
- **THEN** the shared brush popup opens with the compact healing controls bound live to the active brush, shows the pressure warning when unsupported, and closes on Escape or an outside press without consuming that press

#### Scenario: Blend and Replace [healing_blend]
- **WHEN** equivalent repairs use Normal, a non-Normal blend mode, and Replace on a soft brush
- **THEN** the selected mode affects the result and Replace preserves source texture at the soft edge

### Requirement: Healing source selection

For Sampled source, Healing Brush SHALL use the selected sample scope, applying Ignore Adjustment Layers when selected with All Layers. Pattern source SHALL use the chosen pattern without requiring an Alt-click. Spot Healing with Sample All Layers SHALL read the visible composite; with it off SHALL read the active layer. Both tools SHALL write only to the active layer and preserve selection and transparency locks. The selection SHALL also bound solver reads and boundary conditions so colors outside it do not bleed into the repair. A pattern unable to supply texture SHALL fail visibly without changing pixels or history. With Aligned on, the source offset SHALL remain continuous across strokes; with it off, each stroke SHALL restart at the sample point. Healing Brush SHALL use the shared Clone Source slot and transform for sampled strokes and retain Alt-click sampling precedence.

Whole-surface composite and cross-document sources exceeding 4,194,304 pixels SHALL be visibly refused before sampling, without changing pixels or history, until bounded sampling is available.

#### Scenario: Oversized source [healing_source_limit]
- **WHEN** a composite or cross-document source exceeds 4,194,304 pixels
- **THEN** the stroke is visibly refused without changing pixels or history

#### Scenario: Sample scope [healing_sample_scope]
- **WHEN** sampled strokes use Current Layer, Current And Below and All Layers on distinct visible layers
- **THEN** each stroke reads the corresponding layers and writes only to the active layer

#### Scenario: Ignore adjustments [healing_ignore_adjustments]
- **WHEN** All Layers is sampled with and without Ignore Adjustment Layers
- **THEN** adjustment layers are excluded only when the option is selected

#### Scenario: Pattern source [healing_pattern]
- **WHEN** Pattern is selected and a stroke is painted without a sample point
- **THEN** the selected pattern supplies texture and the stroke creates one undoable history state

#### Scenario: Unusable pattern [healing_pattern_failure]
- **WHEN** the selected pattern cannot supply texture
- **THEN** the tool visibly refuses the stroke without changing pixels or history

#### Scenario: Aligned source [healing_aligned]
- **WHEN** two strokes are painted with Aligned on and then with it off
- **THEN** the source offset remains continuous when on and restarts at the sample point for each stroke when off

#### Scenario: Spot sampling [healing_spot_layers]
- **WHEN** Spot Healing repairs an empty layer with Sample All Layers off and on
- **THEN** the enabled stroke reads the visible composite and writes the repair to the active layer, while the disabled stroke reads only the active layer

#### Scenario: Selection and locks [healing_constraints]
- **WHEN** a healing stroke crosses a selection boundary on a transparency-locked layer
- **THEN** it respects the selection and preserves the layer alpha

#### Scenario: Selection bounds the solve [healing_selection_boundary]
- **WHEN** a selection follows a high-contrast boundary next to a repair
- **THEN** colors outside the selection do not bleed into the repair

#### Scenario: Shared transformed source [healing_clone_source]
- **WHEN** a user Alt-clicks a source and changes the Clone Source slot transform before healing
- **THEN** the sampled stroke follows the selected slot and transform and Alt-click does not invoke the temporary eyedropper

### Requirement: Healing document formats

Both healing brushes SHALL visibly refuse 16- and 32-bits-per-channel documents before starting a stroke, without changing pixels or history. On supported 8-bit RGB, grayscale, CMYK, Lab and multichannel documents, they SHALL solve in the document's native channels without implicit RGB conversion. Same-mode RGB and grayscale cross-document sampled sources SHALL remain available while the source document is open and SHALL be refused safely after it closes. Native CMYK, Lab and multichannel documents SHALL support Normal mode sampling from the current layer only when the target carries editable native channels directly; normalized working layers and retained native stores SHALL be visibly refused before a stroke without changing pixels or history; composite scopes, pattern sources, cross-document sources and non-Normal modes in those documents SHALL be visibly refused without changing pixels or history until native compositing semantics are established. Cross-document sampled sources with a depth other than 8 bits per channel or a different color mode SHALL be visibly refused without an edit or history state, including grayscale sources, until an oracle establishes their channel mapping.

#### Scenario: Unsupported depth [healing_depth]
- **WHEN** either healing brush is pressed on a 16- or 32-bit document
- **THEN** it reports unavailability and leaves pixels and history unchanged

#### Scenario: Native color channels [healing_channels]
- **WHEN** a repair is applied to each supported 8-bit color mode
- **THEN** the native color channels are repaired without conversion or loss of channels

#### Scenario: Unsupported native sampling and blending [healing_native_refusal]
- **WHEN** a CMYK, Lab or multichannel document uses a composite sampling scope, pattern source, cross-document source or non-Normal healing mode
- **THEN** the tool visibly refuses without changing pixels or history

#### Scenario: Cross-document source lifetime [healing_cross_document_lifetime]
- **WHEN** a source is sampled from another document of the same mode, used for a stroke, and that source document is closed
- **THEN** the first stroke samples the source and a subsequent stroke is visibly refused without an edit or history state

#### Scenario: Cross-document source compatibility [healing_cross_document]
- **WHEN** the sampled source has a different color mode from the destination, including grayscale and another mode
- **THEN** each is visibly refused without changing pixels or history

### Requirement: Independent Healing Brush Clone Source documents

Each sampled Clone Source slot SHALL retain the open document in which its sample point was set with Healing Brush or Clone Stamp. Healing Brush SHALL resolve the selected slot independently and refuse a slot whose document closed or was replaced without changing pixels or history.

#### Scenario: Switch between sampled documents [healing_slot_documents]
- **WHEN** the user samples different open documents into two slots and selects each slot to heal a third document
- **THEN** each slot supplies its own document's texture, and closing either donor leaves the other slot available

### Requirement: Clone Source transforms on explicit Healing Brush donors

A sampled Healing Brush stroke SHALL apply the slot's scale, rotation, and flip to a donor from the Current And Below scope, the All Layers scope, or another open document using the same coordinate mapping as a sampled current-layer stroke.

#### Scenario: Transform a separate donor surface [healing_donor_transform]
- **WHEN** a sampled stroke repairs an area with an asymmetric donor surface and a scale, rotation, or flip
- **THEN** the repaired texture follows the transformed donor coordinates

### Requirement: Healing Brush tip geometry and input controls

The Healing Brush canvas picker SHALL expose diameter, hardness, spacing, angle, roundness and size control. Healing dabs SHALL use the chosen geometry and size input. Pen Pressure and Stylus Wheel SHALL use their available tablet signals and unavailable controls SHALL visibly indicate their fallback.

#### Scenario: Edit the healing tip [healing_tip_picker]
- **WHEN** the canvas picker opens and the user edits tip geometry and chooses a size input
- **THEN** the controls show the active tip and indicate unavailable device input

#### Scenario: Paint with a configured healing tip [healing_tip_dabs]
- **WHEN** a healing stroke uses a narrow rotated tip, sparse spacing or a reduced pressure multiplier
- **THEN** the accumulated healing coverage follows the geometry and pressure

### Requirement: Compact Healing Brush source and solver controls

Healing Brush SHALL expose a resizable thumbnail chooser for patterns, Clone Source panel presentation, Sample and Ignore Adjustment Layers, Angle, Pressure Size and Diffusion in its options bar. Diffusion SHALL be adjustable from 1 to 7 while Use Legacy is off and smooth the repair more at larger values.

#### Scenario: Choose a pattern [healing_thumbnail_pattern]
- **WHEN** the user opens, resizes and selects from the pattern chooser
- **THEN** it shows thumbnail-only tiles with accessible names and preserves the selected preset payload

#### Scenario: Present Clone Source [healing_clone_presentation]
- **WHEN** the user presses the Clone Source control
- **THEN** it reveals the existing docked panel or toggles its rail flyout without duplicating or hiding an already presented full-size dock

#### Scenario: Adjust diffusion [healing_diffusion]
- **WHEN** Use Legacy is disabled and the Diffusion value is increased
- **THEN** the covered repair retains less high-frequency variation than at the low value and preserves alpha

### Requirement: Healing Brush canvas source gestures

Alt-click on the canvas in Sampled mode SHALL set the current shared Clone Source slot without painting, changing foreground color, or recording history. In Pattern mode Alt-click SHALL neither change the sampled slot nor paint.

#### Scenario: Alt-click in both source modes [healing_sample_pointer]
- **WHEN** the user Alt-clicks with Sampled or Pattern selected
- **THEN** Sampled updates the slot and Pattern leaves it unchanged, and neither creates a history entry

### Requirement: Sampled Healing Brush feedback

A sampled Healing Brush gesture SHALL show a temporary repair on the canvas while painting. Cancellation SHALL discard that repair and release SHALL commit the complete stroke as one history state. Distant source points SHALL preserve the sampled result.

#### Scenario: Sampled stroke previews before release [heal_live]

- **WHEN** a user samples texture and presses and moves the brush on a plain area
- **THEN** a repair appears before release, history stays unchanged until release and tool switching discards the preview

#### Scenario: Distant donor preserves repair [heal_distant]

- **WHEN** a user samples a distant area within the active RGB layer
- **THEN** the committed repair matches the equivalent contiguous-window solve
