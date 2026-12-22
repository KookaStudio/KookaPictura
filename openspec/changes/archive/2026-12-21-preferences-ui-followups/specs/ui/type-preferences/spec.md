## MODIFIED Requirements

### Requirement: Type preferences page presents the type options and glyph protection

The Type preferences page SHALL use Photoshop CS6's two-column layout. The
**Type Options** column SHALL contain `Use Smart Quotes` (on by default),
`Enable Missing Glyph Protection` (on by default), `Show Font Names in English`
(off by default), `Use ESC key to commit text` (off by default), and `Fill New
Type Layers With Placeholder Text` (on by default). The **Choose Text Engine
Options** column SHALL contain independently toggleable, deselectable `East
Asian` and `Middle Eastern and South Asian` choices, plus the note "Changes
will take effect the next time you create a document." The East Asian and
Middle Eastern settings SHALL remain process-wide, off by default, apply to
every open document without recording a document history state, and be saved in
the preferences store and restored on the next start, with the glyph-protection
value applied to the renderer before the first document renders. All Type
preferences SHALL persist across restart.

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

#### Scenario: Text engine choices toggle independently [type_pref_engine_toggles]

- **WHEN** the East Asian and Middle Eastern and South Asian choices are clicked
- **THEN** each toggles independently and either or both can be selected or cleared
