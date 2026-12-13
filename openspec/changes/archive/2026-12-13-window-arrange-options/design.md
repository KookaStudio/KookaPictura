# Design: window-arrange-options

## Decisions

### D1. One tile host with a layout mode

The nine presets are layouts of the existing `DocumentTileHost`, not a second
host. `DocumentTileHost` gains a `Layout` enum and a `setLayout` call; the grid
is still rebuilt in `relayout()` so every host move, open, close, and preset
switch takes the same path. This keeps the "Tile is a layout the user chose"
invariant and the existing pane lifecycle (header, close control, activation,
context menu) unchanged.

Layout cells are described as a block of `columns × rows` and one relative
cell per slot:

- `TileAllVertically`: one row, one column per window.
- `TileAllHorizontally`: one column, one row per window.
- `2-up Vertical` / `3-up Vertical`: two or three columns in one row.
- `2-up Horizontal` / `3-up Horizontal`: one column of two or three rows.
- `3-up Stacked`: two columns, two rows; the large cell is the left column
  spanning both rows, the other two cells stack down the right column.
- `4-up`: a 2×2 block.
- `6-up`: a 3×2 block, filled row by row.

The layout names follow Photoshop's divider orientation: "Vertical" means
vertical columns (side by side) and "Horizontal" means horizontal rows
(stacked).

### D2. Extra documents repeat the block

When more windows are open than a preset's block holds, the block repeats
below the previous one. The last block is compacted: its row count is the
largest `cell.row + cell.rowSpan` used by its panes, so three documents in
`2-up Horizontal` occupy three rows, not four. Empty cells inside a partial
block stay empty. This is an approximation of Photoshop's Arrange Documents
layouts, which show only the preset's slot count and leave the remaining
documents in tabs; Pictura keeps every document visible because its tile host
replaces the tab strip.

### D3. 3-up Stacked leads with the active window

The large pane is the active window, as Photoshop does. `setLayout` takes an
optional lead pane; `relayout()` computes a display order with the lead first
without reordering `panes_`, so the host's pane list stays in document order
and existing grid tests keep their mapping. Closing the lead clears it.

### D4. Match Rotation reuses the view rotation

`ImageView::setRotation` already normalises to (-180, 180] and repaints. The
registry's `matchWindows` gains a rotation flag and copies the active canvas's
rotation to every other loaded canvas. No document data changes, so no history
state is added.

### D5. Separators stay in the C++ menu layout table

The Rust catalogue is the command source; separators are layout and live in
`kSeparators` in `commands.cpp`, keyed by the command they precede. Three rows
(`Cascade`, `Match Zoom`, `New Window For [file]`) give the four sections.

### D6. Derived command ids, no frozen header churn

The new ids are the catalogue's path-derived ids
(`window.arrange.tile.all.vertically`, `window.arrange.2.up.horizontal`, …), so
`const_names` and the generated `command_ids.h` do not change. The C++ shell
uses string literals for the `window.arrange.*` ids today and continues to.

### D7. Docs and trackers in the same change

The menu and frame docs list the Arrange menu, so they change with the code.
`ROADMAP.md` gains a checked item and `PARITY.md` a CC-only row (the presets
and Match Rotation are post-CS6 in the menu; the presets' behavior follows the
older Arrange Documents layouts).
