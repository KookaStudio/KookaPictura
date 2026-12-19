# Default Actions Vignette test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_reset_replace` | Reset Actions with OK on a non-default library | Library contains exactly the default set | `pictura-script::ae_reset_replace` |
| `ae_reset_append` | Reset Actions with Append twice | Existing sets remain and appended default names are unique | `pictura-script::ae_reset_append` |
| `ae_clear_all` | Clear All Actions on a populated library | Library has no sets | `pictura-script::ae_clear_all` |
| `ae_default_provenance` | Inspect `ActionLibrary::default_set()` | Five documented actions, distinct colors, no Adobe preset name | `pictura-script::ae_default_provenance` |
| `ae_vignette_steps` | Inspect the Vignette (selection) action | First action; seven enabled non-modal steps with the documented display names, command ids, and parameters | `pictura-script::ae_vignette_default_steps`, `tst_actions_default::vignetteDefaultActionExists` |
| `ae_default_vignette_play` | Play the compiled-in Vignette (selection) action from the real Actions panel on a document with a selection | Snapshot created; selection feathered; copied layer on top of white filled layer; background hidden; playback finishes with no error | `tst_actions_default::vignetteReplays` |
| `ae_default_vignette_selection` | Play the compiled-in Vignette (selection) action with no selection | Playback stops with a named error; layer stack remains unchanged | `tst_actions_default::vignetteRefusesWithoutSelection` |
