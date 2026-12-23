# Tasks: type-edit-document-close

## 1. Tests first

- [x] 1.1 New Qt Test suite `tst_type_document_close` covering every scenario; register it in the `type` driver.

## 2. App

- [x] 2.1 `tools_input.cpp` / `tools.h`: `unbinding_` guard drops a nested `bindCanvas`.
- [x] 2.2 `tool_type.cpp`: `commitText` keeps a local services pointer (line-neutral).
- [x] 2.3 `ImportSaveCoordinator::Hooks::commitTextEdit`, called at the top of `closeDocument`; the frame wires it to the bound view's text session.

## 3. Trackers

- [x] 3.1 Review `ROADMAP.md` and `PARITY.md` (bug fix; no coverage row expected to move).
