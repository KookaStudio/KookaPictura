## ADDED Requirements

### Requirement: Healing brush options

The options bar SHALL expose Mode for both healing brushes, with Normal, Replace, Multiply, Screen, Darken, Lighten, Color and Luminosity. Healing Brush SHALL expose Sampled and Pattern sources, a pattern picker, Aligned, Sample (Current Layer, Current And Below, All Layers), and Ignore Adjustment Layers for All Layers. Spot Healing SHALL expose Sample All Layers. The chosen values SHALL affect subsequent strokes and remain independent of the other brush's options.

#### Scenario: Controls and state [healing_controls]
- **WHEN** the user changes each healing brush's options and switches between tools
- **THEN** each bar shows its applicable controls and retains their selected values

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

## MODIFIED Requirements

### Requirement: Healing Brush tool

The Healing Brush SHALL require an Alt-click sample point before painting when Sampled source is selected and SHALL transplant the sampled source's texture with the destination's lighting, recording exactly one "Healing Brush" history state per stroke. Painting before a sample SHALL be refused with no history state. Pattern source SHALL not require a sample point.

#### Scenario: Sample then paint

- **WHEN** the `healing_tools` self-test paints before sampling and then Alt-clicks and paints
- **THEN** the first press records nothing and the second records one "Healing Brush" state
