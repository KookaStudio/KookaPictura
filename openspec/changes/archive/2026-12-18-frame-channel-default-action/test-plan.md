# Frame Channel default action test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_default_provenance` | Inspect `ActionLibrary::default_set()` | Six documented actions in order, distinct colors, no Adobe preset name | `pictura-script::ae_default_provenance` |
| `ae_frame_channel_steps` | Inspect the second default action | 27 enabled non-modal steps with documented names, command ids, Stop message/Continue, and parameters | `pictura-script::ae_frame_channel_default_steps`, `tst_actions_default::frameChannelDefaultActionExists` |
| `ae_default_palette_frame_channel` | Start with a persisted palette missing Frame Channel and revision 3 | Frame Channel is inserted after Vignette; revision 4 is persisted | `pictura-script::upgrade_default_actions_adds_missing_frame_channel_after_vignette`, `tst_actions_default::oldPalettePicksUpFrameChannel` |
| `ae_default_frame_channel_play` | Play Frame Channel - 50 pixel on a 100×100 RGB document with Continue accepted | 200×200 canvas, six named channels, white outer 50-pixel ring in Frame Edge, RGB channel active, playback finishes without error | `tst_actions_default::frameChannelReplays` |
| `ap_tree_stop_params` | Expand the default action's Stop step in the Actions tree | Message row with curly quotes and With Continue row appear | `tst_actions_default::frameChannelDefaultActionExists` |
