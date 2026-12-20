## Design

### History snapshot recording

`HistoryPanel` receives the command registry from `PanelHost`. After a
successful `history_api::addSnapshot`, `createSnapshot` records
`panel.history.newSnapshot` with `label`. The existing executor uses the
recorded `label` when present and falls back to the next auto-numbered label for
older empty-parameter steps. Both the panel's Create Snapshot button and the
panel menu's New Snapshot path flow through `createSnapshot`.

### Retouch and toning tool strokes

`ToolStrokeStep` carries an extra `CommandParams` block merged into the engine
stroke settings. `begin_focus`, `begin_smudge`, and `begin_tone` pass their
tool-specific options (`native_tool`, strength/mode/sample-all/protect-detail,
smudge finger painting, tone amount/range/protect-tones/sponge/vibrance/airbrush)
through `begin_native`. `tool_recording::begin_with_extra` captures Native
strokes only when options are supplied; masks and optionless native tools remain
refused. The Rust recorder accepts `replay_kind: native` only for `focus`,
`smudge`, and `tone`.

The C++/Rust replay bridge parses the recorded tool stroke, reconstructs the
`StrokeConfig` and samples, starts the same `Stroke::begin_focus`,
`begin_smudge`, or `begin_tone` path, samples the recorded points, finishes the
stroke, and applies one history state through `finish_replayed_stroke`.
