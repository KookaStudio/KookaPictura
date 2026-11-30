# Proposal: Dynamic Text Block

## Why

`P-TYP-20` records CC 26.8's Dynamic Text Block as missing (#1683). Block
sizes the text to fill a text box: the words are stacked in lines, each line
scaled to span the box, and the layout reflows as the box is resized or the
text edited. Word Gap and Line Gap take the place of word spacing and leading.
#1519 shipped Dynamic Text on shapes and paths (Circle, Arch, Bow, On Path)
and left Block out of scope.

## What changes

- The Dynamic Text menu (options bar and Properties Shape list) gains Block
  after On Path. Block turns a horizontal type layer into Block type in a box:
  paragraph type keeps its box, point or path type takes its layer rect. Each
  change records one "Dynamic Text" history state.
- Block layout: the words (hard line breaks kept) are broken into lines, each
  line sized so it spans the box width, and the stack is shrunk to the box
  height when it would overflow. The break is the one that fills the most of
  the box. The sizes are recomputed whenever the text, the character
  attributes, the gaps, or the box change.
- Word Gap and Line Gap, in percent of each line's size (0–100, defaults 25
  and 0), replace the space between words and the leading between lines.
- The Properties Dynamic Text section shows Word Gap and Line Gap fields,
  enabled for Block; Position and Reverse Direction are disabled for it. Each
  edit records one "Dynamic Text" state. The Character panel's size field is
  disabled, as for the other shapes.
- Free Transform of a Block layer without rotation or skew resizes its box and
  refits; with rotation or skew it transforms the box as paragraph type does.
  The Type tool's box handles resize the box and refit.
- None turns Block off and leaves paragraph type in the same box at the stored
  size. Choosing Circle, Arch, or Bow builds the preset in the box's frame.
- PSD: a Block layer is written as paragraph type in its box at its smallest
  line size, so other readers see plain box type. The private
  `picturaDynamicText` object carries shape 5 (Block) and both gaps, so Pictura
  reopens the layer as Block.

## Capabilities

- Added: `tools/dynamic-text-block`.
- Modified: `tools/dynamic-text` (the menu and the Properties section list
  Block).

## Impact

- `pictura-core`: `DynamicBlock` (word gap, line gap) and `TypeSpec::block`.
- `pictura-codec`: write shape 5 with `wordGap` and `lineGap`;
  `decode_dynamic_block`.
- `pictura-render`: new `type_block.rs` (line breaking, fit, layout, render,
  caret, outline); dispatch from placement, render, caret, overflow, outline,
  `type_content`, `type_layer_spec`, and `transform_type_layer`;
  `apply_block`; `apply_dynamic` clears Block.
- `pictura-app` bridge: `TypeSetting` carries Block as `dynamic_shape` 5 plus
  `block_word_gap` and `block_line_gap`; `type_dynamic_commit` takes the gaps.
- `pictura-app` C++: the menu and Shape list gain Block; Word Gap and Line Gap
  fields in `DynamicTextSection`; `TypeFrame` keeps the gaps through a session;
  new `tst_dynamic_text` cases.

## Out of scope

- Vertical Block type: Block is refused for vertical type.
- Photoshop CC's own Block encoding: undocumented, no CC sample; interop is a
  manual reviewer check.
- Exact CC line breaking and sizing: approximated, see design.
- Writing per-line sizes as EngineData style runs for other readers.
