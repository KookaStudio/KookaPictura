# Proposal: type-edit-document-close

## Why

Issue #1980: closing a document tab while new type is still being set crashes
the app (SIGSEGV). The close removes the tab, unbinding the canvas makes the
Type tool commit its text, and the commit's `changed` signal refreshes the
frame, which binds the canvas again while the first unbind is still running.
The nested unbind clears the tool's services pointer, and the outer commit
then records its action through that null pointer.

Separately, the text was committed only inside the removal, after the
unsaved-changes check, so a document whose only change was the pending text
closed with no prompt and lost the text.

## What Changes

- **Commit before close.** Closing the document that holds the open type
  session commits the text before the unsaved-changes check, so the usual
  Save / Don't Save / Cancel prompt covers it. Closing another document
  leaves the session open.
- **No nested canvas rebind.** A `bindCanvas` call made while the tool
  controller is unbinding its canvas is dropped. The outer call carries the
  newer intent, and a later refresh binds whatever canvas survives. The
  canvas's signals are no longer connected twice.
- **Type commit keeps its services.** The Type tool's commit uses its own copy
  of the services pointer, so a re-entrant deactivate cannot clear it mid-commit.

## Capabilities

### New Capabilities

- `tools/type-edit-document-close`: closing a document during a type edit,
  and canvas rebinding during a tool's deactivate.

### Modified Capabilities

None.

## Impact

`pictura-app` only: `tool_type.cpp`, `tools_input.cpp`, `tools.h`,
`import_save_document.cpp`, `import_save_coordinator.h`, `frame.cpp`, and a
new Qt Test suite `tst_type_document_close`. No engine, codec, or docs change.
