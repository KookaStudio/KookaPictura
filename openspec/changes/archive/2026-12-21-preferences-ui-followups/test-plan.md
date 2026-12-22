# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Theme applies at startup | Open the frame after a stored theme is restored. | The frame chrome and panels use the restored dark theme. | `tst_theme_apply::chromeBuiltUnderRestoredTheme` |
| Brightness shortcut steps the level | Press Shift+F2 and Shift+F1 on the frame. | The brightness level steps up and back down immediately. | `tst_preferences_ui::brightnessShortcutStepsLevel` |
| Brightness persists | Change the brightness level and read the stored preference. | The selected level is saved and restored. | `tst_preferences_ui::brightnessSpinBoxStepsAndAligns` |
| `brightness_pref_field` | Open General preferences, inspect the Brightness spin box, align it with the Theme field, and step it with the arrows. | It is a numeric spin box with arrows, shares the left field edge, applies the level, and persists. | `tst_preferences_ui::brightnessSpinBoxStepsAndAligns` |
| The native bar is used on macOS | Show the frame on macOS. | The menu bar reports native presentation and no in-window bar is drawn. | `tst_native_menu_bar::nativeBarMatchesPlatform` |
| The in-window bar is used elsewhere | Show the frame without a native menu bar. | The menu bar is drawn inside the window frame. | `tst_native_menu_bar::nativeBarMatchesPlatform` |
| Screen modes keep the platform presentation | Enter and leave full-screen screen modes. | The native presentation stays unchanged. | `tst_native_menu_bar::nativeBarUnchangedAcrossScreenModes` |
| Application-menu roles are honoured on macOS | Build the About and Quit menu entries on macOS. | Their menu roles remain eligible for the macOS Application Menu. | manual: native Application Menu placement is verified on a macOS desktop |
| `native_pref_menu` | Build the menu bar and inspect Edit. | Edit contains the Preferences submenu with NoRole and its General command is present. | `tst_preferences_ui::editMenuContainsPreferences` |
| `type_pref_defaults` | Open the Type preferences page with no prior change. | Smart Quotes and Missing Glyph Protection are on; Show Font Names in English, Use ESC key to commit text, East Asian and Middle Eastern are off. | `tst_type_preferences::defaults` |
| A change applies to open documents | Turn Middle Eastern on while a type layer is open. | Paragraph panel exposes direction without a history state. | `tst_type_preferences::engineTogglesPanelVisibility` |
| The settings survive a restart | Change the Type settings, save and load preferences again. | Each setting reads back its changed value. | `tst_type_preferences::persists` |
| `type_pref_layout` | Open the Type preferences page and inspect its groups, controls and note. | Type Options and Choose Text Engine Options groups hold the expected checkboxes, radio choices and note. | `tst_type_preferences::typePageUsesPhotoshopTwoColumnLayout` |
| `type_pref_engine_toggles` | Click East Asian and Middle Eastern and South Asian, including deselecting each and both. | Each toggles independently and both can be selected or cleared. | `tst_type_preferences::typePageUsesPhotoshopTwoColumnLayout` |
