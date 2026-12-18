# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `style-bar-show-all` | Style with Color Overlay and Drop Shadow both off, master switch off; open the dialog; choose fx ▸ Show All Effects. | Both effects and the master switch read on; the square shows the overlay's red. | `tst_layer_style_bar::showAllEffectsTurnsEverythingOn`, `pictura-render::show_all_turns_every_instance_and_the_master_on` |
| `style-bar-delete-hidden` | Two Color Overlays (first off, second blue and on) and an off Drop Shadow; choose Delete Hidden Effects. | One Color Overlay, blue; Drop Shadow gone; list rows rebuilt. | `tst_layer_style_bar::deleteHiddenEffectsKeepsOnInstances`, `pictura-render::delete_hidden_removes_off_instances_and_promotes_the_next` |
| `style-bar-reset-list` | Three Strokes, the second off; choose Reset to Default List; reopen the menu. | Strokes 1 and 3 remain in order; the entry is disabled. | `tst_layer_style_bar::resetDefaultListDropsOffExtras`, `pictura-render::reset_list_drops_only_off_extras` |
| `style-bar-enablement` | Style with one Color Overlay, on; open the fx menu. | Show All, Delete Hidden and Reset to Default List are disabled. | `tst_layer_style_bar::listCommandsDisabledWhenNothingApplies` |
| `style-bar-opaque` | Layer with only a legacy `lrFX` block; run each list action. | Each returns false; block bytes unchanged. | `pictura-render::list_commands_leave_legacy_blocks_untouched` |
| `style-bar-reorder-guard` | Two Color Overlays; select the first, then the second; then select Satin. | Up disabled on the first; down disabled on the last; neither enabled on Satin; up on the second keeps the type. | `tst_layer_style_bar::moveButtonsStayInsideTheType` |
| `style-bar-icons` | Open the dialog on a pixel layer. | fx, add, up, down and trash have a non-null icon, a tooltip and no text. | `tst_layer_style_bar::barButtonsAreIconsWithTooltips` |
| `style-bar-menu-names` | Open the fx menu. | An entry whose shown text (`iconText`) is `Bevel & Emboss`. | `tst_layer_style_bar::fxMenuShowsAmpersandNames` |
| `style-bar-selection-fallback` | Open on Stroke, add two, switch Stroke 3 off, Reset to Default List. | The current row and page are `stroke`. | `tst_layer_style_bar::removedSelectionFallsBackToItsType` |
| `style-defaults-roundtrip` | Drop Shadow page: size 40, Make Default; size 2, Reset to Default. | `dropShadow.size` is 40 and the size spin box shows 40. | `tst_layer_style_bar::makeDefaultThenResetRestores` |
| `style-defaults-factory` | No stored Color Overlay default; opacity 30; Reset to Default. | Opacity 100, colour 0xff0000. | `tst_layer_style_bar::resetUsesFactoryDefaults`, `pictura-render::field_defaults_are_the_new_effect_values` |
| `style-defaults-persist` | Make Default in one dialog, accept it, open a new dialog, change the value, Reset to Default. | The stored value is applied. | `tst_layer_style_bar::defaultsPersistAcrossDialogs` |
| `style-defaults-pages` | Visit Blending Options, Styles, Bevel Contour, then Drop Shadow. | The buttons are hidden on the first three and visible on Drop Shadow. | `tst_layer_style_bar::defaultButtonsOnlyOnEffectPages` |
| Bar appearance on screen | Open Layer Style on a styled layer in the real app. | The icon bar sits under the list like Photoshop's; the icons are legible in light and dark themes. | manual: visual layout and theme legibility are not observable offscreen |
