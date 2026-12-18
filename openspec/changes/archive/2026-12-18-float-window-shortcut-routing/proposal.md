# Proposal

## Why

A floating document window is a top-level `Qt::Window` (#1900). The main
window's menu actions and shortcuts use Qt's window context, which fires only
while the main window is the active window, so tool letters, menu shortcuts and
the other main-window keys did nothing while a top-level float had focus. Only
the application-context Undo worked. Floating panels are `Qt::Tool` windows,
for which Qt keeps the parent's shortcuts working, so they never showed the
fault.

## What Changes

- A top-level floating document window claims a key that no widget inside it
  claimed when the main window owns an enabled window shortcut for that key,
  and fires that shortcut once, as Qt would have from the main window.
- Application-context shortcuts (Undo) stay with Qt, so none fires twice.
- The tagged scenarios of `Keys work in floating windows` gain tests that no
  longer depend on which window the offscreen platform reports active.

## Capabilities

### New Capabilities

- `document/document-windows`: Floating window shortcut routing.

## Impact

`document_float_window.{h,cpp}`, a new `tst_document_float_keys` Qt Test suite,
and `tst_document_float::menuShortcutInFloat`, which no longer skips.
