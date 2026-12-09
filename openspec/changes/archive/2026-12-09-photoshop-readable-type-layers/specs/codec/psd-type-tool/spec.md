# Spec Delta: codec/psd-type-tool

## ADDED Requirements

### Requirement: Authored type blocks follow Photoshop's layout

A type block Pictura authors from scratch SHALL use the EngineData key layout
of a Photoshop CC 2015 type layer:

- only keys Photoshop writes, with its spellings and value kinds;
- the sheet-set entries without an extra wrapper level;
- paragraph run entries with `Adjustments` beside `ParagraphSheet`;
- a `/FontSet` that starts with `AdobeInvisFont` and has no `FontFamily` or
  `FontStyle`;
- Photoshop's kinsoku and mojikumi sets.

`/Language` SHALL be an integer. A new block SHALL write 0 for every language.
A re-author SHALL keep an existing integer whose decoded language the model
did not change. The four trailing `TySh` integers SHALL be zero.

Pictura-modelled data without a confirmed Photoshop key SHALL go in a private
`picturaTypeStyle` object in the text descriptor:

- font family and style;
- the language name;
- the contextual-alternates, swash, oldstyle, stylistic-alternates,
  titling-alternates, ornaments, ordinals and fractions toggles.

The object SHALL also record, as `fontName`, the face that EngineData's first
style run names. The reader SHALL prefer the object while its `fontName` still
names that face, and SHALL fall back to the EngineData keys when the object is
absent or its `fontName` differs. Discretionary ligatures SHALL be read from `DLigatures`, falling
back to `DiscretionaryLigatures`.

#### Scenario: The skeleton matches the Photoshop reference layout [type_layout_matches_reference]

- **WHEN** a point-type block is authored with no existing EngineData
- **THEN** its EngineData key paths and value kinds equal the committed Photoshop CC 2015 reference layout, and each run style key is a sheet-set style key of the same kind

#### Scenario: The skeleton matches Photoshop-saved files [type_layout_matches_corpus]

- **WHEN** `PICTURA_PSD_CORPUS` names Photoshop-saved PSDs with point or paragraph type layers
- **THEN** a skeleton of the same shape has the same key layout as each of those layers

#### Scenario: Language is an integer index [type_language_index]

- **WHEN** a block is authored with language `French`
- **THEN** every `/Language` in the EngineData is the integer 0, and reading the block back reports `French`

#### Scenario: A re-author keeps Photoshop's language index [type_language_index_kept]

- **WHEN** a block whose run has `/Language 4` is re-authored for an unrelated attribute
- **THEN** the run's `/Language` is still 4

#### Scenario: Pictura-only style survives in the private object [type_private_style]

- **WHEN** a block is authored with family `Times New Roman`, style `Bold`, swash and fractions on
- **THEN** the EngineData holds no `FontFamily`, `FontStyle`, `Swash` or `Fractions` key, and reading the block back reports that family, style, swash and fractions

#### Scenario: A stale private object is ignored [type_private_style_stale]

- **WHEN** a block authored with family `Times New Roman` and swash on has its EngineData font renamed to `ArialMT` while the private object is kept
- **THEN** reading the block back reports family `ArialMT` and swash off

#### Scenario: An earlier Pictura block still opens [type_legacy_block_reads]

- **WHEN** a block carries `FontFamily` in its font set, a string `/Language`, `DiscretionaryLigatures` and `Swash` in its style, and no private object
- **THEN** the reader reports that family, language, discretionary ligatures and swash

#### Scenario: An earlier Pictura block is rebuilt on re-author [type_legacy_block_rebuilt]

- **WHEN** a block whose font set entry carries `FontFamily` is re-authored
- **THEN** the result has the skeleton layout and no `FontFamily` key

#### Scenario: The TySh rectangle is zero [type_tysh_rect_zero]

- **WHEN** any type block is authored
- **THEN** the four trailing integers of the encoded `TySh` are 0

#### Scenario: Pictura type opens editable in Photoshop [type_opens_in_photoshop]

- **WHEN** a PSD and a Photoshop PDF with a point and a paragraph type layer are saved from Pictura and opened in Photoshop CC 2015
- **THEN** Photoshop reports no rasterized type layers and the text is editable
