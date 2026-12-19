## MODIFIED Requirements

### Requirement: Records only recordable commands

While recording is active, the system SHALL append every recordable executed
command as a step containing the command identity and the parameter values in
effect at execution time. A parameterless command SHALL append a step with no
parameters. A handler MAY report its own step with the confirmed parameter
values; a recordable catalogue command executed through the command bus whose
handler does not report a step SHALL be appended when it completes, except that
a command whose modal dialog was cancelled SHALL NOT be appended. Commands whose
recording completes asynchronously (file open/save, modal tool sessions) SHALL
report their step on completion. A command that is not recordable SHALL NOT be
appended. The system SHALL classify every implemented catalogue command that is
recordable and every recordable Brush/Pencil tool stroke as Adobe-verified,
app-native, or non-recordable, and a coverage check SHALL fail when any such
executable has no classification. Native tool-specific strokes and mask strokes
are outside this release's recording surface. A refused or failed command SHALL
NOT be appended.

#### Scenario: UI commands are recorded automatically [ae_record_ui_command]

- **WHEN** recording is active and the user runs a recordable menu command through the command bus, such as Select All or New Layer
- **THEN** one command step is appended; a cancelled modal dialog appends nothing, and New Layer records the confirmed layer options

#### Scenario: Crop tool records and replays [ae_crop_record_replay]

- **WHEN** recording is active and the user commits a Crop tool box, then plays the action on another document
- **THEN** one `image.crop` step carries the crop rectangle and options and playback crops the document to the same rectangle

### Requirement: Tool-stroke recording extension

Allow Tool Recording SHALL default on; a session that persisted the earlier off
default SHALL migrate to on once. When Allow Tool Recording is on, the system
SHALL record a completed Brush or Pencil stroke as one step containing the tool
identity, its settings at stroke start, and the ordered input samples. Playback
SHALL replay that stroke through the same tool engine. Native tool-specific
strokes and mask strokes are outside this requirement and SHALL be refused with
a named diagnostic until their replay paths land. The step SHALL be app-native
and SHALL NOT be represented as an Adobe-compatible `.atn` step. The sample
count and payload size SHALL be bounded; a stroke over the bound SHALL be refused
with a named diagnostic and SHALL NOT corrupt the action. The app-native payload
SHALL carry a format version.

#### Scenario: Tool recording defaults on [ae_tool_default]

- **WHEN** a fresh session or an older session that saved the off default records a Brush stroke
- **THEN** Allow Tool Recording is on and the stroke is appended as one tool step
