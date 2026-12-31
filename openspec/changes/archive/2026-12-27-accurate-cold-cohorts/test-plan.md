# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| cfc_opaque | Write an opaque local test PSD, open, edit, compare CPU output, count region composites after the edit, undo and save in both modes. Repeat with translucent generated input. Supply a wrong reference, then an exact reference. | Original direction preserved, opaque 255 to 128, one render per deferred region read, visible reversible edit and identical saved bytes. Only the exact reference passes. | `pictura-app::opaque_local_profile_is_reversible`, `pictura-app::profile_metrics_preserve_open_edit_and_saved_samples`, `pictura-app::first_full_edit_profile` |
| cfc_identity | Check clean, dirty and unavailable checkout metadata at collection, collect reports, vary input bytes or profile and compare. Omit the backend or direction. | Mismatches and incomplete identities invalid, revision and pool populated. | `pictura-testkit::cold_revision_tracks_checkout_state`, `pictura-render::cold_profile_rejects_unlike_inputs_and_builds`, `pictura-render::cold_engine_profile`, `pictura-app::first_full_edit_profile` |
| cfc_backend | Check CPU observation and fallback round trip. | Requested and executed backends and fallback remain distinct. | `pictura-render::cold_profile_reports_backend_fallback`, `pictura-app::first_full_edit_profile` |
| cfc_private_input | Try missing, hidden and unchanged targets. Inspect child errors. | Explicit failure without private content. | `pictura-app::profile_local_input_errors_are_redacted`, `pictura-app::first_full_edit_child_failure_is_reported` |
