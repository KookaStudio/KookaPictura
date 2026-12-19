## MODIFIED Requirements

### Requirement: Tool-stroke recording extension

Allow Tool Recording SHALL default on; a session that persisted the earlier off
default SHALL migrate to on once. When Allow Tool Recording is on, the system
SHALL record a completed Brush, Pencil, Blur, Sharpen, Smudge, Dodge, Burn, or
Sponge stroke as one step containing the tool identity, its shared settings and
tool-specific options at stroke start, and the ordered input samples. Playback
SHALL replay that stroke through the same tool engine with the recorded options.
Mask strokes and other native tool-specific strokes are outside this
requirement and SHALL be refused with a named diagnostic until their replay
paths land. The step SHALL be app-native and SHALL NOT be represented as an
Adobe-compatible `.atn` step. The sample count and payload size SHALL be bounded;
a stroke over the bound SHALL be refused with a named diagnostic and SHALL NOT
corrupt the action. The app-native payload SHALL carry a format version.

#### Scenario: Retouch tool stroke replays [ae_retouch_tool_replay]

- **WHEN** a Blur stroke is recorded with Allow Tool Recording on and the action is played on a document with the same image
- **THEN** the same stroke geometry and blur options are applied and the resulting pixels match the recorded stroke

## ADDED Requirements

### Requirement: History snapshot records and replays

Creating a History snapshot while Actions recording is active SHALL append one
`panel.history.newSnapshot` step carrying the snapshot label. Playback SHALL
create a snapshot with that recorded label; a persisted step without a label
SHALL fall back to the next auto-numbered snapshot label.

#### Scenario: History snapshot records and replays [ae_history_snapshot_record_replay]

- **WHEN** recording is active and the user clicks Create Snapshot, then plays the action on another document
- **THEN** one `panel.history.newSnapshot` step carries the snapshot label and playback creates a snapshot with the same label
