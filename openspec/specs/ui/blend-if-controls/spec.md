# ui/blend-if-controls Specification

## Purpose
Allow users to edit and preview supported layer tonal blending ranges from Blending Options.

## Requirements

### Requirement: Edit layer blending ranges
The Blending Options page SHALL expose Gray ranges for RGB, grayscale, CMYK and Lab layers including pass-through groups, and individual document channels in RGB, CMYK and Lab for This Layer and Underlying Layer. Other modes SHALL disable editing and replacement. Each editable range SHALL offer black and white handles with split halves. Editing one range SHALL preserve all other typed ranges and channel groups.

#### Scenario: Edit source and backdrop [bif_ranges]
- **WHEN** the user edits source and backdrop handles on Gray and an RGB channel
- **THEN** the canvas previews each change and the other ranges remain unchanged

#### Scenario: Unsupported document mode [bif_modes]
- **WHEN** Blending Options opens in a mode outside RGB, grayscale, CMYK and Lab
- **THEN** the channel selector, both sliders and replacement action are disabled and attempted edits leave the document unchanged

#### Scenario: CMYK and Lab channels [bif_document_channels]
- **WHEN** a user edits CMYK or Lab ranges
- **THEN** the menu offers Gray plus Cyan, Magenta, Yellow and Black or Lightness, a and b, the preview evaluates split ranges on the corresponding document channel projection, and opaque data still requires explicit replacement

#### Scenario: Pass-through group [bif_group]
- **WHEN** a user edits a pass-through group's ranges
- **THEN** children retain access to the backdrop, the range gates the change from the entry backdrop to the child result, and opaque data still requires explicit replacement

#### Scenario: Split a handle [bif_split]
- **WHEN** the user splits and moves black or white handles for source or backdrop
- **THEN** the interval follows the ordered linear factors and inclusive equal-endpoint steps defined in the design, defaults retain both extremes, and the range survives reopening

#### Scenario: Commit and cancel [bif_history]
- **WHEN** the user accepts or cancels range edits
- **THEN** acceptance creates one undoable change and cancellation restores the opening typed and raw state

#### Scenario: Save ranges [bif_save]
- **WHEN** an edited layer is saved to PSD and reopened
- **THEN** its source, backdrop, and channel ranges are retained

#### Scenario: Cached preview updates [bif_cache]
- **WHEN** a lower layer's range is edited repeatedly while a cached composite prefix exists
- **THEN** every preview and committed composite reflects the latest range

### Requirement: Preserve opaque blending ranges
An unparseable nonempty blending-ranges block SHALL disable editing until the user explicitly chooses to replace it after being told replacement discards the opaque data. Opening, declining replacement, cancelling the dialog, or saving without replacement SHALL preserve the block byte-for-byte. Replacement SHALL start at default ranges and be undoable.

#### Scenario: Opaque ranges are preserved or deliberately replaced [bif_opaque]
- **WHEN** a layer has an unparseable nonempty block
- **THEN** edits are disabled until explicit replacement; declining or cancelling retains the exact block, while accepting replacement creates one undoable change

### Requirement: Drag split Blend If pointers independently

Both Blend If sliders SHALL allow either half of a separated black or white pointer to move independently on an ordinary drag. At press time, halves within three logical pixels SHALL move together on an ordinary drag, preserving their numeric separation. Alt SHALL select an individual half even at the same position. A drag SHALL retain its selected behavior until release. Endpoints SHALL stay ordered. When hits on black and white pointers have equal distance to their offset hit centers, the nearer actual anchor SHALL win; if actual anchor distances also tie, a press above y=24 SHALL select black and a press at or below y=24 SHALL select white. Ties between halves of the same pointer SHALL retain the existing behavior.

#### Scenario: Overlapping black and white hit targets [bif_overlap]

- **WHEN** black and white hit centers are equally distant from a press
- **THEN** the closer actual anchor selects its pointer; if the anchor distances also tie, a press above y=24 selects black and a press at or below y=24 selects white, including with Alt

#### Scenario: Refine and reunite a split pointer [bif_refine_split]

- **WHEN** the user drags either half of a separated pointer, brings the halves close, and drags again
- **THEN** independent drags keep the opposite endpoint fixed, reversal before release remains independent, the next ordinary drag moves both halves together, and Alt can split them again
