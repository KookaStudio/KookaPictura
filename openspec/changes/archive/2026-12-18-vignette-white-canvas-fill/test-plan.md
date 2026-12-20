# Vignette white canvas fill test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_default_vignette_play` | Play the compiled-in Vignette (selection) action on a document with a selected region | The copied layer sits over a full-canvas white layer, pixels outside the selection are white, the source layer is hidden, and playback finishes without error | `tst_actions_default::vignetteReplays` |
| `ae_default_vignette_selection` | Play the compiled-in Vignette (selection) action with no selection | Playback stops with a named error and the layer stack remains unchanged | `tst_actions_default::vignetteRefusesWithoutSelection` |
| `ae_default_palette_upgrade` | Upgrade a persisted palette lacking Vignette, then one whose existing Vignette Fill lacks whole-layer scope | Missing Vignette is inserted first; an existing Vignette Fill gains whole-layer scope; the current revision is persisted | `pictura-script::upgrade_default_actions_adds_missing_vignette_first`, `pictura-script::upgrade_default_actions_updates_vignette_fill_scope`, `tst_actions_default::oldPalettePicksUpVignette`, `tst_actions_default::oldVignetteFillPicksUpWholeLayer` |
