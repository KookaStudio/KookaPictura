## ADDED Requirements

### Requirement: High-depth document extra channels

Document extra channels SHALL follow the document bit depth: 8-bit documents
keep one 8-bit working plane per channel, 16-bit documents store native `u16`
samples, and 32-bit documents store native `f32` samples. `Channel` SHALL remain
the 8-bit working plane (`Plane<u8>`) and `Selection` SHALL remain an 8-bit
coverage mask. For 16/32-bit documents the native samples SHALL live in the
document's retained source planes and SHALL stay in sync with the working
channel plane: the working plane SHALL equal the native plane narrowed by the
shared `Samples::narrow_to_u8` rule.

#### Scenario: A 16-bit extra channel keeps u16 samples [hdc_16_store]
- **WHEN** a 16-bit document holds a document extra channel
- **THEN** the document exposes the channel's native `u16` samples while the
  working `Channel` plane holds their high bytes

#### Scenario: A 32-bit extra channel keeps f32 samples [hdc_32_store]
- **WHEN** a 32-bit document holds a document extra channel
- **THEN** the document exposes the channel's native `f32` samples while the
  working `Channel` plane holds the shared narrowed bytes

#### Scenario: An 8-bit document stays 8-bit [hdc_8_store]
- **WHEN** an 8-bit document holds a document extra channel
- **THEN** the channel has no separate native sample store and its working plane
  is authoritative

### Requirement: High-depth selection channel conversion

`Selection::to_channel` and `Selection::from_channel` SHALL remain the 8-bit
working conversions. For high-depth channels, `pictura-select` SHALL provide
`Selection::to_channel_samples(depth)` to widen 8-bit coverage to `u16`
(`v * 257`) or `f32` (`v / 255`), and
`Selection::from_channel_samples(samples, width, height)` to validate the
sample count and narrow native samples to an 8-bit selection. `from_channel_samples`
SHALL return a size-mismatch error when the sample count is not
`width * height`.

#### Scenario: A selection widens to 16-bit samples [hdc_to_16]
- **WHEN** an 8-bit selection with coverage 64 is converted to 16-bit samples
- **THEN** each sample is `64 * 257 = 16448`

#### Scenario: A 32-bit channel narrows to a selection [hdc_from_32]
- **WHEN** a 32-bit channel holding `0.5` is converted to a selection
- **THEN** the selection coverage is `128`

#### Scenario: Wrong high-depth sample length errors [hdc_len_error]
- **WHEN** `from_channel_samples` is given fewer samples than `width * height`
- **THEN** it returns a size-mismatch error

#### Scenario: Selection coverage round-trips at high depth [hdc_sel_round_trip]
- **WHEN** an 8-bit selection is widened to 16-bit or 32-bit samples and narrowed back
- **THEN** every coverage byte equals the original selection

### Requirement: Native-precision combine on Save Selection

Saving a selection into an existing 16/32-bit channel SHALL combine the
channel's native coverage with the widened 8-bit selection using the selection
model's operation: Replace = incoming; Add = `max(base, incoming)`; Subtract =
`max(base - incoming, 0)`; Intersect = rounded product at the sample scale
(`round(a * b / 65535)` for `u16`, `a * b` in unit space for `f32`). The
combine SHALL NOT quantize the existing channel's fractional coverage to 8-bit.
For a `Selected Areas` channel the base and result SHALL be complemented in the
native domain (`65535 - v` / `1.0 - v`). The operation SHALL record one history
state and undo SHALL restore the previous native samples exactly.

#### Scenario: Replace writes widened selection [hdc_combine_replace]
- **WHEN** a selection holding 64 is saved with Replace into a 16-bit channel
- **THEN** the native channel holds `16448` per pixel

#### Scenario: Add preserves fractional native coverage [hdc_combine_add]
- **WHEN** a 16-bit channel holding `0x8001` is saved with Add using a selection
  holding 64
- **THEN** the native channel remains `0x8001`, not the 8-bit-widened `0x8000`

#### Scenario: Intersect keeps native precision [hdc_combine_intersect]
- **WHEN** a 16-bit channel holding `0x8001` is saved with Intersect using a
  selection holding 128
- **THEN** the result is the rounded `u16` product and is not quantized to a
  multiple of 257

#### Scenario: 32-bit combine preserves fractional values [hdc_combine_f32]
- **WHEN** a 32-bit channel holding `0.25` is saved with Add using a selection
  holding 128 (`0.50196`)
- **THEN** the native channel holds the widened selection value and a later
  Subtract keeps its fractional precision

#### Scenario: Undo restores the native channel bytes [hdc_undo_native]
- **WHEN** Save Selection edits a high-depth channel and the history is undone
- **THEN** the native channel samples and working plane equal their previous
  values

#### Scenario: Selected Areas combines in native space [hdc_selected_native]
- **WHEN** a 16-bit Selected Areas channel is saved with Add
- **THEN** the native complement is combined and the stored plane remains the
  complemented result

### Requirement: Load Selection from a high-depth channel

Loading a selection from a 16/32-bit channel SHALL derive its coverage from the
native samples, complementing them first when the channel is `Selected Areas`,
and narrow the canonical coverage to the 8-bit `Selection` using the shared
narrowing rule. Invert and the load combine SHALL then operate in 8-bit
selection space and record one history state.

#### Scenario: Load narrows native coverage [hdc_load_narrow]
- **WHEN** a 16-bit channel holding `0x8040` is loaded
- **THEN** the selection coverage is `0x80` (128)

#### Scenario: Selected Areas complements before narrowing [hdc_load_selected]
- **WHEN** a 32-bit Selected Areas channel holding `0.9` is loaded
- **THEN** the native value is complemented to `0.1` before narrowing to 25

### Requirement: High-depth channel operations keep native samples

New Channel SHALL append a zero native plane at the document depth. Duplicate
Channel SHALL widen the duplicated coverage into the destination's document
depth. Transform Channel SHALL shift the native plane by the same offset as the
working plane. Channel Options sense toggle SHALL complement both the native
plane and the working plane. Delete Channel SHALL remove the native plane at the
channel index so later channels keep their samples aligned.

#### Scenario: New Channel adds a native zero plane [hdc_new_channel]
- **WHEN** New Channel is invoked on a 16-bit document
- **THEN** the new channel has a `u16` zero plane and an all-zero working plane

#### Scenario: Moving a high-depth channel preserves fractional samples [hdc_move_channel]
- **WHEN** a 16-bit channel holding fractional samples is translated by `(dx, dy)`
- **THEN** the native samples move with the same offset and retain their low bits

#### Scenario: Sense toggle complements native samples [hdc_toggle_native]
- **WHEN** a 16-bit channel holding `0x8001` is switched to Selected Areas
- **THEN** the native plane holds `0x7ffe` and the working plane is complemented

#### Scenario: Deleting a high-depth channel removes its native plane [hdc_delete_native]
- **WHEN** the first of two high-depth channels is deleted
- **THEN** the second channel's native samples remain attached to it in order
