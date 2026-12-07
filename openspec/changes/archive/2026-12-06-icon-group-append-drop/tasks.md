# Tasks

## 1. Tests first

- [x] 1.1 Add the five `tst_panels_parity` append/boundary/centre cases from
  `test-plan.md`.

## 2. Compact drop grammar

- [x] 2.1 Move `resolveIconicDrop` and `stripInsertionIndexAt` into
  `panel_column_iconic.cpp`.
- [x] 2.2 Resolve the end-of-group append target below a group's last icon in
  rules 1 and 3.
- [x] 2.3 Fix `applyPanelDrop` to adjust the source index before clamping.

## 3. Close-out

- [x] 3.1 Run the Qt panel suite, the headless self-test, and the guard,
  file-size, and OpenSpec gates.
- [ ] 3.2 Archive the change with the PR.
