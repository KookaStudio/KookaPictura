# Design

## Context

`CommandRegistry::refresh()` enables a command when it is implemented, has a handler, passes its optional `setEnabledProvider` predicate, and is not blocked. Commands with no provider stay enabled with no document.

## Goals / Non-Goals

**Goals:** An enablement requirement for every implemented command, and the Help-documented greying cases.

**Non-Goals:** A CS6 screenshot pass; replacing providers that express state the matrix cannot (zoom limits, undo depth, clipboard contents).

## Decisions

- **Table.** `pictura-script/src/command_catalogue/enablement.rs` maps each catalogue command id to a `Requires` record:
  - `document`
  - `modes`: a bitmask over Bitmap, Grayscale, Duotone, Indexed, RGB, CMYK, Lab and Multichannel
  - `depths`: 1, 8, 16 and 32
  - `selection`
  - `min_layers`
  - `source`: `Help`, when the CS6 Help states the rule, or `Approximated`

  Rows name shared constants (`DOC`, `FILTER_16`, `ADJUST_32`, …) so a rule is written once. No row needs an active layer kind or a read-only test, so the record carries neither; the per-command providers keep that finer state.
- **Every catalogue command.** The table covers the whole catalogue, not only rows marked implemented, because several commands are switched on at runtime with `setImplemented`.
- **No missing rows.** Commands that work without a document (New, Open, Preferences, workspace and window commands) carry an explicit `Requires::NONE`.
- **Evaluation.** `CommandSpecRow` carries the row over the existing bridge. One bridge call, `enablement_state(view)`, returns the active document's state as the same bits. `CommandRegistry::refresh()` asks its state provider once and ANDs the row with the existing provider. A registry without a state provider skips the matrix, so standalone registry tests are unaffected. `applyState()` and `detachedAction()` share the same `enabled()` check, so they now also honour the transform-lock block provider, which they skipped before; a greyed item's shortcut is dead wherever its action came from.
- **Sources.** The 16-bit and 32-bit filter lists come from `docs/06-filters/filters-overview.md` (the Help's lists, transcribed). The 32-bit adjustment, adjustment-layer and selection lists come from the 32-bpc availability matrix in `docs/04-image-ops/32-bit-hdr.md`. Pictura's own filter entries (Last Filter, Convert for Smart Filters, Pictura Raw, Digimarc) are approximated.
- **Verification.**
  - Rust tests check that every implemented catalogue id has exactly one row, that no row names an unknown id, and that the Help-sourced cases hold.
  - A Qt test opens documents in representative states and checks greying through the real registry.

## Risks / Trade-offs

- ponytail: most rows are `Approximated`. The CS6 per-item matrix is unsourced (menus.md, Open questions), so each row reflects what the engine can execute. The ceiling is a screenshot pass against CS6.
- Greying commands that used to be enabled can break tests that dispatch handlers without a document. Those tests open a document first.
