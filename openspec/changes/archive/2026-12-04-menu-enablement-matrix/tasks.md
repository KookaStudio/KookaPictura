# Tasks

## 1. Tests first

- [x] 1.1 Write `pictura-script` enablement table tests (coverage, Help-sourced rows).
- [x] 1.2 Write `tst_menu_enablement` per the test plan.

## 2. Enablement matrix

- [x] 2.1 Add `command_catalogue/enablement.rs` with a row for every implemented command and expose it over the bridge.
- [x] 2.2 Build an `EnablementContext` once per `CommandRegistry::refresh()` and AND the row with the providers.

## 3. Close-out

- [x] 3.1 Update `ROADMAP.md`, `PARITY.md`, the parity-gap register and `STATE.md`; archive the change.
