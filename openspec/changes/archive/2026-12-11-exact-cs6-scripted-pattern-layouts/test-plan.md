# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| pattern_scripts_exact | Fill the fixed 7x5 tile with each script over 256x256 and 257x193, classify both render and capture to source-tile pixels; use the statistical envelope for Random. | Per-script placement, orientation, symmetry and gap agreement within tolerance on both canvases; Random matches its envelope rather than exact positions. | `pictura-paint::brick_matches_capture`, `pictura-paint::crossweave_matches_capture`, `pictura-paint::random_matches_capture_envelope`, `pictura-paint::spiral_matches_capture`, `pictura-paint::symmetry_matches_capture` |
| pattern_scripts_seed | Render each script twice for the same tile, script and rectangle. | Both renders are identical; Random Fill is deterministic from the fixed seed. | `pictura-paint::scripts_replay_identically` |
| pattern_scripts_variance | Compare each render's per-channel spread with its capture's. | Each script's colour/brightness variance stays inside the capture's visual envelope. | `pictura-paint::brick_matches_capture`, `pictura-paint::crossweave_matches_capture`, `pictura-paint::random_matches_capture_envelope`, `pictura-paint::spiral_matches_capture`, `pictura-paint::symmetry_matches_capture` |
| pattern_scripts | Render each script twice with an asymmetric tile in a large region; inspect each layout. | Deterministic; brick stagger, perpendicular weave, scatter, outward spiral and mirrored symmetry are observable. | `pictura-app::scripted_pattern_geometry_and_determinism` |
| pattern_script_bounds | Fill a small region and request work above the admitted bounds. | Small result is deterministic; excessive operation is refused without a partial edit or history. | `pictura-app::scripted_pattern_bounds`, `tst_pattern_authoring::scriptBounds` |
| pattern_script_edit | Fill with selection, opacity and preserve transparency, then undo. | Clipping and alpha policy are honored; undo restores. | `tst_pattern_authoring::scriptEdit` |
| pattern_script_cancel | Cancel the dialog after selecting a script. | No pixels or history change. | `tst_pattern_authoring::scriptCancel` |
