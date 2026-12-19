## MODIFIED Requirements

### Requirement: Tool-stroke recording extension

Allow Tool Recording SHALL default on; a session that persisted the earlier off
default SHALL migrate to on once. When Allow Tool Recording is on, the system
SHALL record a completed Brush, Pencil, Color Replacement, Mixer Brush, Clone
Stamp, Pattern Stamp, History Brush, Art History Brush, Eraser, Background
Eraser, Blur, Sharpen, Smudge, Dodge, Burn, or Sponge stroke as one step
containing the tool identity, its shared settings and tool-specific options at
stroke start, and the ordered input samples. Playback SHALL replay that stroke
through the same tool engine with the recorded options. Mask strokes and other
native tool-specific strokes are outside this requirement and SHALL be refused
with a named diagnostic until their replay paths land. The step SHALL be
app-native and SHALL NOT be represented as an Adobe-compatible `.atn` step. The
sample count and payload size SHALL be bounded; a stroke over the bound SHALL be
refused with a named diagnostic and SHALL NOT corrupt the action. The app-native
payload SHALL carry a format version.

#### Scenario: Brush stroke replays [ae_tool_replay]

- **WHEN** a brush stroke is recorded with Allow Tool Recording on and the action is played
- **THEN** the same stroke geometry is painted and one tool history state is recorded

#### Scenario: Tool settings are captured [ae_tool_settings]

- **WHEN** a Brush stroke is recorded with non-default tool settings
- **THEN** playback uses the settings captured at stroke start, not the current ones

#### Scenario: Tool recording can be turned off [ae_tool_off]

- **WHEN** an action is recorded with Allow Tool Recording off
- **THEN** tool strokes are not appended as steps

#### Scenario: Tool recording defaults on [ae_tool_default]

- **WHEN** a fresh session or an older session that saved the off default records a Brush stroke
- **THEN** Allow Tool Recording is on and the stroke is appended as one tool step

#### Scenario: Retouch tool stroke replays [ae_retouch_tool_replay]

- **WHEN** a Blur stroke is recorded with Allow Tool Recording on and the action is played on a document with the same image
- **THEN** the same stroke geometry and blur options are applied and the resulting pixels match the recorded stroke

#### Scenario: Paint, stamp, and eraser strokes replay [ae_paint_tool_replay]

- **WHEN** a Color Replacement, Mixer Brush, Clone Stamp, Pattern Stamp, History Brush, Art History Brush, Eraser, or Background Eraser stroke is recorded and the action is played on a document with the same image
- **THEN** one tool-stroke step captures its tool options and samples and playback reproduces the resulting pixels

#### Scenario: An oversized stroke is refused [ae_tool_limit]

- **WHEN** a recorded stroke exceeds the sample or payload bound
- **THEN** the step is refused with a named diagnostic and the action is unchanged

## ADDED Requirements

### Requirement: Toolbar tool commands record and replay

When Allow Tool Recording is on, the system SHALL record completed toolbar
actions that are not paint strokes as app-native command steps carrying the
values that produced them: Gradient (`tool.gradient`), Paint Bucket
(`tool.paintBucket`), Magic Eraser (`tool.magicEraser`), Move (`tool.move`),
the marquee tools (`tool.marquee`), the lasso tools (`tool.lasso`), Magic Wand
(`tool.magicWand`), Quick Selection (`tool.quickSelection`), Perspective Crop
(`tool.perspectiveCrop`), Spot Healing Brush (`tool.spotHealing`), Healing Brush
(`tool.healing`), Patch (`tool.patch`), Content-Aware Move
(`tool.contentAwareMove`), and Red Eye (`tool.redEye`). Playback SHALL apply the
same tool operation with the recorded parameters and SHALL create its normal
history or selection state. A cancelled or refused tool action SHALL NOT append
a step.

#### Scenario: Gradient and Paint Bucket record and replay [ae_fill_tool_record_replay]

- **WHEN** recording is active and the user draws a Gradient or fills with the Paint Bucket, then plays the action on another document
- **THEN** one `tool.gradient` or `tool.paintBucket` step carries the tool options and playback reproduces the same pixels

#### Scenario: Selection and Move record and replay [ae_selection_move_record_replay]

- **WHEN** recording is active and the user makes a marquee, lasso, Magic Wand, or Quick Selection selection, or moves a layer, then plays the action
- **THEN** one tool command step carries the selection or move geometry and playback recreates the same selection or layer position

#### Scenario: Healing and crop tool commands record and replay [ae_healing_crop_record_replay]

- **WHEN** recording is active and the user commits Perspective Crop, Magic Eraser, Spot Healing, Healing Brush, Patch, Content-Aware Move, or Red Eye, then plays the action
- **THEN** one tool command step carries the recorded geometry and options and playback applies the same edit
