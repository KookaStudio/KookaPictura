# History snapshot and retouch action replay test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_retouch_tool_replay` | Record an action while making a Blur stroke over a black/white edge, stop, then play the action on an identical new document | One `toolStroke` step records tool `Blur` with `native_tool: focus` and non-sharpen options; playback reproduces the same blurred edge pixel | `tst_actions_default::blurToolRecordsAndReplays` |
| `ae_history_snapshot_record_replay` | Record an action while clicking the History panel's Create Snapshot button, stop, then play the action on a new document | One `panel.history.newSnapshot` step carries the recorded label; playback adds a snapshot with that same label | `tst_actions_default::historySnapshotRecordsAndReplays` |
| `hp_snapshot_action_record` | Click Create Snapshot from the History panel while recording | A snapshot appears and one action step records `panel.history.newSnapshot` with its label | `tst_actions_default::historySnapshotRecordsAndReplays` |
