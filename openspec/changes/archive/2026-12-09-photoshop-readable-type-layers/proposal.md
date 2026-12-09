# Proposal

## Why

Adobe Photoshop CC 2015 opens Pictura-written type layers as pixel layers. It
reports "Some of the type layers in this document were rasterized because an
error prevented them from being read" (#1781). PSD and Photoshop PDF (#1513)
are both affected because they carry the same `TySh` block. P-FMT-10 stays
Partial until type layers open editable.

A Pictura-written file and a Photoshop-saved one differ in the `TySh` block's
EngineData:

- `/Language` is written as a string (`(English: USA)`). Photoshop writes an
  integer index (`0`). The merge path writes the string too, so a Photoshop
  file that Pictura re-saves after a text edit is affected as well.
- Style- and paragraph-sheet set entries gain an extra `StyleSheet` or
  `ParagraphSheet` level, and the paragraph-sheet entry carries an
  `Adjustments` dict. In a paragraph run entry, `Adjustments` sits beside
  `ParagraphSheet`, not inside it.
- `/FontSet` entries carry `FontFamily` and `FontStyle`, which Photoshop never
  writes. The set also omits `AdobeInvisFont`.
- The style data omits keys Photoshop always writes: `StrokeColor`,
  `FillFirst`, `YUnderline`, `OutlineWidth`, `BaselineDirection`,
  `CharacterDirection`, `HindiNumbers`, `Kashida`, `DiacriticPos`. It spells
  `DLigatures` as `DiscretionaryLigatures`, and it adds OpenType keys whose
  Photoshop names are unconfirmed.
- `/KinsokuSet` and `/MojiKumiSet` are empty. Photoshop writes its two
  kinsoku sets and four mojikumi sets.
- The trailing four integers of `TySh` hold the text box. Photoshop writes
  zeros.

## What Changes

- The from-scratch EngineData follows the key layout of a Photoshop CC 2015
  type layer. It uses Photoshop's keys only, with Photoshop's spellings and
  value types.
- `/Language` is an integer. Every language is written as `0` (English: USA)
  until Adobe's index table is known (#1785). The merge path keeps an
  existing integer when the language was not changed.
- Data Pictura models but Photoshop's layout does not carry moves to a private
  `picturaTypeStyle` object in the text descriptor: font family and style, the
  language name, and the OpenType toggles whose Photoshop keys are
  unconfirmed. Photoshop and other readers ignore the key. The reader prefers
  it and falls back to the EngineData keys, so files written earlier still
  open.
- A block written by an earlier Pictura (a `/FontSet` entry carrying
  `FontFamily`) is rebuilt from the skeleton on re-author, not merged.
- The reader reads `DLigatures`, falling back to `DiscretionaryLigatures`.
- The `TySh` trailing rectangle is written as zeros.
- Tests compare the written layout with a committed key-layout reference taken
  from a Photoshop CC 2015 sample (key paths and value kinds, no Adobe bytes).
  They also compare it with Photoshop-saved PSDs through `PICTURA_PSD_CORPUS`
  (never committed).
- Not in scope, by owner decision: a document-level `Txt2` block. It is added
  in this change only if the owner's Photoshop check still shows rasterized
  type.

## Capabilities

### Modified Capabilities

- `codec/psd-type-tool`: the authored EngineData follows Photoshop's layout,
  and Pictura-only style data moves to a private descriptor key.

## Impact

- `crates/pictura-codec/src/type_write.rs` (skeleton, merge, `TySh` rect),
  a new `type_write/photoshop_layout.rs` for the skeleton, and
  `crates/pictura-codec/src/engine_data.rs` (reader fallbacks).
- New fixture `crates/pictura-codec/tests/fixtures/photoshop_type_layout.txt`.
- `PARITY.md` and `ROADMAP.md` P-FMT-10: unchanged until the owner confirms in
  Photoshop.
