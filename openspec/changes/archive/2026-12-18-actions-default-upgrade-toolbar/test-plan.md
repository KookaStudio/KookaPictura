# Actions default upgrade and toolbar test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_default_palette_upgrade` | Load an older persisted palette lacking Vignette, then one whose Vignette command steps have modal dialog replay enabled; start the app | Vignette (selection) is inserted first in `Default Actions`, existing actions remain, legacy Vignette steps replay without dialogs, and the current revision is persisted | `pictura-script::upgrade_default_actions_adds_missing_vignette_first`, `pictura-script::upgrade_default_actions_clears_vignette_dialog_replay`, `tst_actions_default::oldPalettePicksUpVignette`, `tst_actions_default::oldVignetteModalFlagsCleared` |
| `ap_toolbar_selection` | Clear the Actions tree selection, select the Vignette action row, then clear again | Play is disabled, enabled immediately on selection, and disabled again after clearing | `tst_actions_default::toolbarPlayFollowsSelection` |
