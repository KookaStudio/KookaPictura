# Design

## Model

`TypeSpec` and `TextStyle` gain `runs: Vec<CharacterRun>`, where a run is a length in UTF-16 units and its `CharacterAttrs`. EngineData, `QString` and the session's caret all count UTF-16 units, so no layer converts indices.

An empty list means one style, held in `character` as today. Otherwise the lengths sum to the text's length and `character` equals the first run's. One function, `normalize_runs`, enforces this: it clips or extends the last run to the text, drops empty runs, merges equal neighbours, and clears a list of one. Every constructor of a mixed spec goes through it.

Anti-aliasing and Fractional Widths are layer-wide in CS6, so all runs share them.

## Layout

Text with one style keeps the present code path, so its pixels and goldens cannot move. Mixed horizontal type takes a new module, `type_runs.rs`. It owns shaping, wrapping, placement, caret stops, baselines and painting for mixed text.

- A line is shaped run by run. Kerning and ligatures do not cross a run boundary.
- A line's ascent and descent are the largest of its runs'. Its leading is the largest of its runs' leadings. An empty line takes the style at its position.
- All runs of a line share its baseline; baseline shift and super/subscript move a run off it.
- Every caret stop of a line spans that line's ascent and descent, so the selection highlight is one even band.
- Underline and strikethrough are drawn per run segment.

Outlines (Create Work Path, Convert to Shape) and the type mask use the same glyphs. PDF export writes mixed type as pixels.

CS6's exact line metrics for mixed type have no oracle here. This is an approximation and no parity is claimed.

## Layers that cannot mix

`supports_runs(spec)` is true for horizontal type with no path, warp or Dynamic Text. For other type the bridge passes no runs and the controls restyle the whole layer, as now. A mixed layer that is then warped, turned vertical or put on a path takes its first run's style.

## Storage

The reader resolves every `StyleRun` entry with the code that now reads the first. `RunLengthArray` counts the trailing return that EngineData adds, so the last run loses it on read and regains it on write.

The writer starts each run from an original entry, so keys Kooka Pictura does not model survive: the entry at the same position when the run count is unchanged, else the one that covered the run's first character. OpenType choices with no known EngineData key go in a private `picturaTypeRuns` list, as `picturaTypeStyle` does for one style. A run in a new face adds that face to `FontSet`.

## Bridge and session

`TypeSetting` carries the runs across the bridge as a list of length, family and `CharacterSetting`. Every preview, commit and update already takes that struct, so no signature changes.

`TypeStyleRuns` (C++) holds a session's runs inside `TypeTextEdit`, whose one insertion point splices both. Inserted text takes the pending caret style if one is set, else the style before the caret. Clipboard text inside one session is plain text and takes the style at the caret.

A control change is a function on a style that sets only the changed attribute. The session applies it to each run it touches, and the panel and menus apply it to each run of a layer, so other differences survive without comparing attribute sets. The bar and the panel compare the shown styles field by field and leave a differing field blank. `TypeOptions` holds the first style's value with an unsaved mark for each mixed field, so choosing that same value still counts as a change.

Picking a color for text of several colors shows no live preview: Cancel would have no one color to restore.

## Scope limits

Named character and paragraph styles still apply to a whole layer, and set only the attributes they define. #1929 covers swatches.
