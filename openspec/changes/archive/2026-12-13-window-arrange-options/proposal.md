# Proposal: window-arrange-options

## Why

Issue #1836 asks for the `Window > Arrange` menu shown in the reference
screenshot: the document layout presets (`Tile All Vertically`, `Tile All
Horizontally`, `2-up Horizontal`, `2-up Vertical`, `3-up Horizontal`, `3-up
Vertical`, `3-up Stacked`, `4-up`, `6-up`), `Match Rotation`, and spacers that
split the submenu into its four sections. Pictura currently ships only
`Cascade`, `Tile`, `Float in Window`, `Float All in Windows`, `Consolidate All
to Tabs`, `Match Zoom`, `Match Location`, `Match All`, and `New Window For
[file]`, in one unbroken list.

The layout presets are the CC-era placement of the long-standing Photoshop
Arrange Documents layouts. The CS6 Help PDF does not document them, so this
change records them as an owner-requested extension rather than a CS6 contract.

## What Changes

- Add the nine layout presets plus `Match Rotation` to the command catalogue,
  in the screenshot's order, and wire them to the window registry.
- Add a layout mode to the tile host: one row of columns, one column of rows,
  fixed 2-up/3-up blocks, 3-up stacked (active window large), a 2×2 grid, and a
  3×2 grid. Extra documents repeat the block; a partial last block uses only
  the rows its panes need.
- `Match Rotation` copies the active canvas rotation to every other window.
- Add the three `Window > Arrange` separators: after `Consolidate All to Tabs`,
  after `Float All in Windows`, and after `Match All`.
- Update the long-form menu and frame docs, `ROADMAP.md`, and `PARITY.md`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `document/document-windows`: new Arrange layout presets, Match Rotation, and
  the Arrange menu's section separators.

## Impact

- `crates/pictura-script/src/command_catalogue/entries.rs` and
  `crates/pictura-script/src/command_catalogue/enablement/rows.rs`: the ten
  command rows.
- `crates/pictura-script/tests/golden/catalogue.tsv` and
  `crates/pictura-script/tests/catalogue.rs`: the golden table and its count.
- `crates/pictura-app/cpp/document_tile_host.{h,cpp}`: the layout mode and
  block placement.
- `crates/pictura-app/cpp/document_registry.{h}`,
  `crates/pictura-app/cpp/document_registry_arrange.cpp`, and
  `crates/pictura-app/cpp/menu_window_arrange.cpp`: the registry call and the
  command handlers.
- `crates/pictura-app/cpp/commands.cpp`: the three separators.
- `crates/pictura-app/cpp/tests/tst_document_arrange_layouts.cpp` and
  `crates/pictura-app/cpp/tests/CMakeLists.txt`: the new Qt Test suite.
- `docs/02-ui-ux/menus.md`, `docs/02-ui-ux/application-frame.md`,
  `docs/03-tools/rotate-view.md`, `ROADMAP.md`, `PARITY.md`: the contract and
  trackers.
- No new dependencies.
