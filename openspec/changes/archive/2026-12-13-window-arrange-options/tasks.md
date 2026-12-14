# Tasks

- [x] 1. Add the nine layout presets and `Match Rotation` to the Rust command
      catalogue in the screenshot's order; add their enablement rows and update
      the golden table and its count.
- [x] 2. Add `DocumentTileHost::Layout`, the block placement, and the lead-pane
      handling to the tile host; expose `layout()`, `rowCount()`, and
      `setLayout()`.
- [x] 3. Route the presets through `DocumentRegistry::tileWindows(Layout)` and
      wire the ten command handlers in `menu_window_arrange.cpp`.
- [x] 4. Add `rotation` to `DocumentRegistry::matchWindows` and the
      `Match Rotation` handler.
- [x] 5. Add the three `Window > Arrange` separators to `commands.cpp`.
- [x] 6. Add `tst_document_arrange_layouts.cpp` (layout presets, repeat block,
      preset switch, disabled state, Match Rotation, and menu sections) and
      register it in the Qt Test document driver.
- [x] 7. Update `docs/02-ui-ux/menus.md`, `docs/02-ui-ux/application-frame.md`,
      `docs/03-tools/rotate-view.md`, `ROADMAP.md`, and `PARITY.md`.
- [x] 8. Run the catalogue tests, the new Qt suite, `openspec validate --all
      --strict`, and `python3 scripts/check-test-plan.py`.
