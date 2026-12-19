# Wood Frame default action test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_reset_replace` | Reset Actions with OK | Library contains exactly the default set | `pictura-script::ae_reset_replace` |
| `ae_reset_append` | Reset Actions with Append | Existing library kept and default set appended with unique name | `pictura-script::ae_reset_append` |
| `ae_clear_all` | Clear All Actions | Library empties and panel shows empty state | `pictura-script::ae_clear_all` |
| `ae_vignette_steps` | Inspect the first default action | Seven enabled non-modal steps with documented names/commands/params | `pictura-script::ae_vignette_default_steps`, `tst_actions_default::vignetteDefaultActionExists` |
| `ae_frame_channel_steps` | Inspect the second default action | 27 enabled non-modal steps with documented names/commands/params | `pictura-script::ae_frame_channel_default_steps`, `tst_actions_default::frameChannelDefaultActionExists` |
| `ae_default_palette_upgrade` | Start with an older persisted palette/revision | Missing Vignette inserted, Fill scope updated, modal flags cleared, revision persisted | `pictura-script::upgrade_default_actions_updates_vignette_fill_scope`, `pictura-script::upgrade_default_actions_clears_vignette_dialog_replay`, `tst_actions_default::oldPalettePicksUpVignette`, `tst_actions_default::oldVignetteFillPicksUpWholeLayer`, `tst_actions_default::oldVignetteModalFlagsCleared` |
| `ae_default_palette_frame_channel` | Start with a persisted palette missing Frame Channel and revision 3 | Frame Channel is inserted after Vignette; revision advances | `pictura-script::upgrade_default_actions_adds_missing_frame_channel_after_vignette`, `tst_actions_default::oldPalettePicksUpFrameChannel` |
| `ae_default_provenance` | Inspect `ActionLibrary::default_set()` | Seven documented actions in order with distinct colors and no Adobe preset name | `pictura-script::ae_default_provenance` |
| `ae_wood_frame_steps` | Inspect the third default action | 22 enabled non-modal steps with documented names, command ids, nested Play, and parameters | `pictura-script::ae_wood_frame_default_steps`, `tst_actions_wood_frame::woodFrameDefaultActionExists` |
| `ae_default_palette_wood_frame` | Start with a persisted palette missing Wood Frame and revision 4 | Wood Frame is inserted after Frame Channel; revision 5 is persisted | `pictura-script::upgrade_default_actions_adds_missing_wood_frame_after_frame_channel`, `tst_actions_wood_frame::oldPalettePicksUpWoodFrame` |
| `ae_default_wood_frame_play` | Play Wood Frame - 50 pixel on a 100×100 RGB document with Continue accepted at the nested Stop | 200×200 canvas, Frame layer with Bevel & Emboss above a copied image layer with Inner Shadow and the original layer, foreground colour set, temporary channels deleted, selection cleared, playback finishes without error | `tst_actions_wood_frame::woodFrameReplays` |
| `ap_tree_wood_frame_params` | Expand the default Wood Frame action in the Actions tree | Every step shows its documented name and parameter rows with Photoshop-style labels | `tst_actions_wood_frame::woodFrameDefaultActionExists` |
