# Design

## Context

Photoshop gives no reason when it rasterizes a type layer, so which difference
it rejects cannot be known without it. The change therefore removes every
difference between Pictura's EngineData and the layout of a Photoshop CC 2015
type layer (`psd_photoshop.psd` in the owner's corpus, CreatorTool "Adobe
Photoshop CC 2015 (Windows)"). The owner then checks the result in Photoshop.
The strongest suspect is the `/Language` value type: the engine's parser
expects an integer there and gets a string.

## Decisions

### D1 Skeleton layout

The from-scratch EngineData mirrors the reference:

- `EngineDict/ParagraphRun`:
  - `DefaultRunData` is `<< /ParagraphSheet << /DefaultStyleSheet 0
    /Properties << >> >> /Adjustments << /Axis [ 1.0 0.0 1.0 ] /XY [ 0.0 0.0 ]
    >> >>`.
  - Each `RunArray` entry is `<< /ParagraphSheet << /Name (Basic Paragraph)
    /DefaultStyleSheet 0 /Properties << … >> >> /Adjustments << … >> >>`, as in
    the reference.
- `EngineDict/StyleRun`:
  - `DefaultRunData` is `<< /StyleSheet << /StyleSheetData << >> >> >>`.
  - The single run carries the full modelled `StyleSheetData`. Photoshop writes
    only the keys that differ from the Normal sheet; a full run is the same
    data stated explicitly.
- `ResourceDict` and `DocumentResources`:
  - Photoshop's two kinsoku sets and four mojikumi sets.
  - `ParagraphSheetSet` entries hold `/Name`, `/DefaultStyleSheet` and
    `/Properties` directly. `StyleSheetSet` entries hold `/Name` and
    `/StyleSheetData` directly.
  - `/FontSet` is `[ AdobeInvisFont, <face> ]`. Each entry holds `/Name`,
    `/Script 0`, `/FontType 0` and `/Synthetic 0`. `/Font` indexes the face,
    so it is 1. `FontType` 0 follows the reference; `ponytail:` its meaning
    (OpenType vs TrueType) is unconfirmed.
- `StyleSheetData` carries the reference's keys, in its order: `Font`,
  `FontSize`, `FauxBold`, `FauxItalic`, `AutoLeading`, `Leading`,
  `HorizontalScale`, `VerticalScale`, `Tracking`, `AutoKerning`, `Kerning`,
  `BaselineShift`, `FontCaps`, `FontBaseline`, `Underline`, `Strikethrough`,
  `Ligatures`, `DLigatures`, `BaselineDirection 2`, `Tsume`,
  `StyleRunAlignment 2`, `Language`, `NoBreak false`, `FillColor`,
  `StrokeColor`, `FillFlag true`, `StrokeFlag false`, `FillFirst true`,
  `YUnderline 1`, `OutlineWidth 1.0`, `CharacterDirection 0`,
  `HindiNumbers false`, `Kashida 1`, `DiacriticPos 2`. Constants are the
  reference's values.

The skeleton moves to `type_write/photoshop_layout.rs`, so `type_write.rs`
stays under the 1200-line cap.

### D2 Language

`/Language` is written as an integer. Only `0 = English: USA` is proven, so
every new layer writes 0 (owner decision; the index table is a follow-up
issue). On merge, an existing integer is kept when the model's language equals
the language the reader decoded from it, so re-saving a Photoshop German layer
keeps its index. Otherwise 0 is written. The reader decodes 0 as English: USA.
Any other integer decodes to the default, as it does today.

### D3 Private style object

The text descriptor gains `picturaTypeStyle` (an object, like
`picturaDynamicText`). It holds:

- `fontFamily` and `fontStyle`: always written;
- `language`: always written;
- `contextualAlternates`, `swash`, `oldstyle`, `stylisticAlternates`,
  `titlingAlternates`, `ornaments`, `ordinals`, `fractions`: booleans, always
  written.

It also holds `fontName`: the face EngineData's first style run names, as
the reader decodes it. The reader applies the object over the EngineData-derived
style only while `fontName` still names that face. A tool that rewrites the font
in EngineData but keeps the unknown key leaves a stale object, which is then
ignored (review of #1787).
Without it (Photoshop files, and files written before this change) the reader
uses EngineData: `FontFamily`/`FontStyle` in the font set, the string
`/Language`, and the old feature keys, so earlier Pictura files open as
before.

### D4 Earlier Pictura blocks

The merge path keeps unknown keys, which suits Photoshop-authored blocks. A
block written by an earlier Pictura carries the old nesting and non-Photoshop
keys throughout, and all of its keys are modelled. When the existing tree's
font set has an entry with `FontFamily`, the author emits the skeleton instead
of merging.

The merge also stops writing `FontFamily`/`FontStyle` and the unconfirmed
feature keys. It writes `DLigatures`, and `/Language` per D2.

### D5 TySh rectangle

The trailing four `i32` are written as zeros, as in the reference. Decoding
still reads them, but nothing derives geometry from them on write.

### D6 Tests

- `photoshop_type_layout.txt` lists the reference's key paths, one per line:
  list indices normalised to `[]`, followed by the value kind (`dict`, `list`,
  `int`, `real`, `bool`, `string`). It covers `EngineDict` except the run
  style data, `ResourceDict` and `DocumentResources`. Text and numeric values
  are left out: it is format structure, not Adobe's bytes. The skeleton for a
  point-type spec must produce exactly that set. The run style data keys must
  be a subset of the sheet set's `StyleSheetData` keys, with the same kinds.
- The corpus test reads `PICTURA_PSD_CORPUS`. For every PSD whose XMP
  CreatorTool names Adobe Photoshop and that has type layers, it compares each
  layer's layout with a skeleton of the same shape (point or paragraph) under
  the same rule. `Rendered` is compared only under `Cookie/Photoshop`, whose
  shape-specific keys depend on the kind. With the owner's paragraph sample
  this covers box type.

## Risks

- If Photoshop still rasterizes, the remaining candidates are `Txt2` and the
  `Rendered` line cache. The owner's check decides, and `Txt2` is then added
  in this change.
- Writing 0 for every language changes hyphenation and spelling in Photoshop
  for non-English text until the table lands. Pictura's own reopen keeps the
  name.
