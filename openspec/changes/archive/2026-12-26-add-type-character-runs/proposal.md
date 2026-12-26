# Proposal

## Why

A type layer holds one character style. Selecting a word and changing its size restyles the whole layer (#2015), although `docs/` says character settings apply to the selected characters. Opening a PSD with several styles keeps its pixels, but the first edit collapses it to one style.

## What Changes

- A type layer can hold runs: consecutive stretches of text, each with its own character attributes.
- With characters selected in a type session, the options bar and the Character panel change only the selection. With a caret, they set the style of what is typed next. With no session, they change that one attribute across the whole layer.
- A field whose attribute differs within the selection is blank.
- Mixed text wraps, aligns, places the caret, decorates and paints with each run's own metrics.
- Runs are read from and written to PSD, recorded in actions, and kept by undo.

Type on a path, warped type, Dynamic Text and vertical type keep one style per layer. Paragraph attributes stay per layer.

## Capabilities

### New Capabilities

- `tools/type-character-runs` defines styling part of a type layer, its layout, and its storage.

### Modified Capabilities

- `codec/psd-type-tool` keeps the style runs it re-authors.
- `tools/type-outline` traces every run.

## Impact

pictura-core's type model, pictura-codec's EngineData reader and writer, pictura-render's horizontal type layout, the type bridge, the Type tool, its options bar, the Character panel, and type actions. Layers with one style render and save as before.
