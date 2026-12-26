# Actions engine test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| ae_panel_edits | Move and duplicate steps, assign and clear shortcuts under both platforms | Stable order, invalid edits rejected, unique shortcut owner | `pictura-script::panel_edits_preserve_order_and_key_ownership` |
| ae_panel_sessions | Record, reserve and resolve commands, then play through a stop, compare step scopes and cancel set playback | Pending work blocks playback, waiting preserves cursor, completion and cancellation clear it, single step stops at one row | `pictura-script::panel_recording_and_playback_transitions`, `pictura-script::panel_playback_scopes_and_cancellation` |
| ae_panel_rows | Snapshot nested actions, disable a step and change document facts during playback | IDs and fields reflect the tree and playback reports a missing document or follows the current selection | `pictura-script::panel_snapshot_tracks_branches_and_flags` |
| ae_panel_restore | Serialize, replace during recording and append malformed bytes | Recording stops, restored sets survive failed append with diagnostic | `pictura-script::panel_restore_ends_sessions_and_reports_errors` |
