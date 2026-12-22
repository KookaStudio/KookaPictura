## MODIFIED Requirements

### Requirement: Type preferences page presents the type options and glyph protection

The Type preferences page SHALL use Photoshop CS6's two-column layout. The
**Type Options** column SHALL contain `Use Smart Quotes` (on by default),
`Enable Missing Glyph Protection` (on by default), `Show Font Names in English`
(off by default), `Use ESC key to commit text` (off by default), and `Fill New
Type Layers With Placeholder Text` (on by default). The **Choose Text Engine
Options** column SHALL contain `East Asian` and `Middle Eastern and South
Asian` choices, plus the note "Changes will take effect the next time you
create a document." The East Asian and Middle Eastern settings SHALL remain
process-wide, off by default, apply to every open document without recording a
document history state, and be saved in the preferences store and restored on
the next start, with the glyph-protection value applied to the renderer before
the first document renders. All Type preferences SHALL persist across restart.

#### Scenario: Defaults [type_pref_defaults]

- **WHEN** the Type preferences page is opened without any prior change
- **THEN** Use Smart Quotes is on, Enable Missing Glyph Protection is on, Show Font Names in English is off, Use ESC key to commit text is off, East Asian is off, and Middle Eastern is off

#### Scenario: A change applies to open documents

- **WHEN** the Middle Eastern setting is turned on while a type layer is open
- **THEN** the Paragraph panel exposes its direction control without recording a history state

#### Scenario: The settings survive a restart

- **WHEN** the Type settings are changed and the session is saved and loaded again
- **THEN** each setting reads back its changed value and the renderer reports the saved glyph-protection value

#### Scenario: The Type page uses the Photoshop two-column layout [type_pref_layout]

- **WHEN** the Type preferences page is opened
- **THEN** it shows a Type Options group with the type checkboxes and a Choose Text Engine Options group with the East Asian and Middle Eastern and South Asian choices and the restart note

## ADDED Requirements

### Requirement: Type options govern quotes, font names and the commit key

While `Use Smart Quotes` is on, straight double and single quotes typed or
pasted into a type session SHALL be converted to typographic opening or closing
quotes according to the preceding character; while it is off, straight quotes
SHALL be kept. While `Show Font Names in English` is on, font lists SHALL show
each family's English name while still resolving the original family. While
`Use ESC key to commit text` is on, Escape SHALL commit the active type session
instead of cancelling it; while it is off, Escape SHALL cancel.

#### Scenario: Smart quotes convert typed quotes [type_pref_smart_quotes]

- **WHEN** Use Smart Quotes is on and the user types `"Hello"` in a type session
- **THEN** the committed text uses typographic opening and closing double quotes, and turning the option off keeps straight quotes

#### Scenario: Show Font Names in English displays English family names [type_pref_font_names_english]

- **WHEN** Show Font Names in English is turned on
- **THEN** the font list displays the English family name resolved from the font's name table

#### Scenario: ESC key commits text when enabled [type_pref_esc_commit]

- **WHEN** Use ESC key to commit text is on and the user presses Escape during a type session
- **THEN** the text commits and the session closes instead of being cancelled
