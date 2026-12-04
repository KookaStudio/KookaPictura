# Design

## Context

`CommandRegistry::refresh()` enables a command when it is implemented, has a handler, passes its optional `setEnabledProvider` predicate, and is not blocked. Commands with no provider stay enabled with no document.

## Goals / Non-Goals

**Goals:** An enablement requirement for every implemented command, and the Help-documented greying cases.

**Non-Goals:** A CS6 screenshot pass; replacing providers that express state the matrix cannot (zoom limits, undo depth, clipboard contents).

## Decisions

- **Table.** `pictura-script/src/command_catalogue/enablement.rs` maps each implemented command id to a `Requires` record:
  - `document`, plus a `not_read_only` flag
  - `modes`: a bitmask over Bitmap, Grayscale, Duotone, Indexed, RGB, CMYK, Lab and Multichannel
  - `depths`: 8, 16 and 32
  - `selection`
  - `layer`: any, pixel, text, shape, smart object, adjustment or fill, or not the background
  - `min_layers`
  - `source`: `Help`, when the CS6 Help states the rule, or `Approximated`
- **No missing rows.** Commands that work without a document (New, Open, Preferences, workspace and window commands) carry an explicit `Requires::NONE`.
- **Evaluation.** The table is exposed over the existing cxx bridge. `CommandRegistry::refresh()` builds one `EnablementContext` snapshot from the active view and ANDs `requires.satisfied(ctx)` with the existing provider.
- **Filters.** Filter rows derive mode and depth sets from the filter table where it already declares them.
- **Verification.**
  - Rust tests check that every implemented catalogue id has exactly one row, that no row names an unknown id, and that the Help-sourced cases hold.
  - A Qt test opens documents in representative states and checks greying through the real registry.

## Risks / Trade-offs

- ponytail: most rows are `Approximated`. The CS6 per-item matrix is unsourced (menus.md, Open questions), so each row reflects what the engine can execute. The ceiling is a screenshot pass against CS6.
- Greying commands that used to be enabled can break tests that dispatch handlers without a document. Those tests open a document first.
