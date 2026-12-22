# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Theme applies at startup | Open the frame after a stored theme is restored. | The frame chrome and panels use the restored dark theme. | `tst_theme_apply::chromeBuiltUnderRestoredTheme` |
| Brightness shortcut steps the level | Press Shift+F2 and Shift+F1 on the frame. | The brightness level steps up and back down immediately. | `tst_preferences_ui::brightnessShortcutStepsLevel` |
| Brightness persists | Change the brightness level and read the stored preference. | The selected level is saved and restored. | `tst_preferences_ui::brightnessSliderAndFieldStayInStep`, `tst_theme_apply::brightnessStepApplies` |
| `brightness_pref_slider` | Open General preferences, move the Brightness slider, then edit the numeric field and commit. | Both controls show the same level, the shell brightness changes, and the level persists. | `tst_preferences_ui::brightnessSliderAndFieldStayInStep` |
| `gamut_prefs` | Open Transparency & Gamut, change colour and opacity, Apply, then change again and Cancel. | Accepted values survive reopening; cancelled values are restored. | `tst_proof_setup::gamutPreferencesAcceptAndCancel` |
| `gamut_prefs_picker` | Click the Gamut warning colour swatch and choose a colour in the opened dialog. | The standard Pictura Color Picker opens and the swatch takes the chosen colour. | `tst_proof_setup::gamutPreferencesUsePicturaPicker` |
| `gamut_prefs_slider` | Change the Warning opacity spin box, then its slider, and Apply. | Spin box and slider stay in step and Apply saves the opacity. | `tst_proof_setup::gamutOpacitySliderFollowsNumericField` |
| `type_pref_defaults` | Open the Type preferences page with no prior change. | Smart Quotes and Missing Glyph Protection are on; Show Font Names in English, Use ESC key to commit text, East Asian and Middle Eastern are off. | `tst_type_preferences::defaults` |
| A change applies to open documents | Turn Middle Eastern on while a type layer is open. | Paragraph panel exposes direction without a history state. | `tst_type_preferences::engineTogglesPanelVisibility` |
| The settings survive a restart | Change the Type settings, save and load preferences again. | Each setting reads back its changed value. | `tst_type_preferences::persists` |
| `type_pref_layout` | Open the Type preferences page and inspect its groups, controls and note. | Type Options and Choose Text Engine Options groups hold the expected checkboxes, radio choices and note. | `tst_type_preferences::typePageUsesPhotoshopTwoColumnLayout` |
| `type_pref_smart_quotes` | Type quoted text with Smart Quotes on, then off. | On produces typographic quotes; off keeps straight quotes. | `tst_type_preferences::smartQuotesConvertTypedQuotes` |
| `type_pref_font_names_english` | Toggle Show Font Names in English and resolve an English family name. | The font-name helper returns the English family name and the preference reaches the font list delegate. | `tst_type_preferences::showFontNamesInEnglishAffectsFontLists` |
| `type_pref_esc_commit` | Start a type session with Use ESC key to commit text on, type text, and press Escape. | The text commits and the session closes. | `tst_type_preferences::escKeyCommitsTextWhenEnabled` |
