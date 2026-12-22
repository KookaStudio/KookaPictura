# Design

## Brightness

The General page keeps the `NumericField` named `preferencesBrightness` and
adds a horizontal `QSlider` named `preferencesBrightnessSlider` with the same
0..`Theme::kLevelCount - 1` range. Slider changes programmatically sync the
field (which does not emit) and emit `brightnessLevelChanged`; field changes
sync the slider with signals blocked and emit the same signal. Programmatic
`setBrightnessLevel` updates both.

## Gamut warning

The colour swatch calls `ColorPickerDialog::getColor`, which honours the
General Color Picker preference (Adobe-style Pictura picker or system picker).
The opacity row keeps the `QSpinBox` named
`preferencesGamutWarningOpacity` and adds a horizontal `QSlider` named
`preferencesGamutWarningOpacitySlider` over 0..100; each control updates the
other.

## Type page

The page moves to its own translation unit `preferences_type_page.cpp` and
uses an `QHBoxLayout` with two `QGroupBox` columns:

- **Type Options**: checkboxes for `useSmartQuotes` (default on),
  `missingGlyphProtection` (on), `showFontNamesInEnglish` (off),
  `useEscKeyToCommit` (off), and `fillPlaceholderText` (on).
- **Choose Text Engine Options**: radio buttons **East Asian** and **Middle
  Eastern and South Asian** mapped to the existing `typeShowAsianOptions` and
  `typeMiddleEastern` preferences, plus an information icon and the CS6 note
  "Changes will take effect the next time you create a document."

The existing `setCheckboxForTest`/`checkboxForTest` hooks accept the old
`showAsianTextOptions` and `middleEastern` keys so the current tests keep
working.

## New type preferences

Three boolean fields join the `[type]` preference schema and
`preference_fields.inc`:

- `typeUseSmartQuotes` (default true)
- `typeShowFontNamesInEnglish` (default false)
- `typeUseEscKeyToCommit` (default false)

Process-wide flags in `type_key_filter` carry Smart Quotes and ESC-to-commit to
the active type session. `applySmartQuotes` decides opening versus closing
quotes from the character before the insertion point (start of text,
whitespace, or opening punctuation opens). The Type tool applies it to typed
text and pasted text. Escape commits instead of cancelling when enabled.

`font_combo` carries the English font-name flag. `englishFamilyName` reads the
sfnt `name` table of the resolved face and prefers the English Windows/Unicode
family record, falling back to the original family. The font-row delegate paints
and measures the English name while keeping the original family for font lookup
and sample rendering.

## Persistence and wiring

The frame stores the three new booleans, loads them in `loadTypePreferences`,
updates the process-wide flags when the dialog changes them, and saves the
session. The Preferences dialog exposes setters for the new checkboxes and
signals matching the existing type-preference pattern.
