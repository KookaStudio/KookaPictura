# Design: type-edit-document-close

## Context

`ImportSaveCoordinator::closeDocument` is the one path behind the tab close
button, File > Close, Close All, and Exit. It checks the document's modified
flag, may prompt, and then calls `DocumentRegistry::removeDocument`. Removal
destroys the canvas, whose `forgetCanvas` hook calls
`ToolController::bindCanvas(nullptr)`. That unbinds the canvas, and the active
tool's `onDeactivate` runs. For the Type tools this commits the open session.

## Decisions

### Commit pending type before the modified check

A new coordinator hook, `commitTextEdit(PictureView*)`, runs at the top of
`closeDocument` before the modified check. The frame implements it: when the
tool controller is bound to that view and its text session is active, it calls
`commitText()`. The document is then modified when the commit added a layer or
changed one, and the existing prompt follows. Cancel keeps the document open
with the committed text. Closing a document that is not the bound one does not
touch the session, which belongs to the active document.

Approximation: `docs/` does not describe closing during a type edit. CS6 commits
type before most commands, and this follows that. No oracle proves it.

### Drop a nested bindCanvas during unbind

`ToolController` sets `unbinding_` (a `QScopedValueRollback`) around the
`unbindCanvas()` call in `bindCanvas`. A `bindCanvas` that arrives while it is
set returns at once. It is not replayed: in the close path the outer call is
`bindCanvas(nullptr)` for a canvas being destroyed, and replaying the nested
request could bind that dying canvas again. The frame refreshes after the
removal, and that refresh binds the surviving canvas.

### Local services copy in commitText

`commitText` reads `ctx_` once into a local. This is defence in depth for any
other re-entrant path that runs `onDeactivate` during a commit. `tool_type.cpp`
sits at the 1200-line hard cap, so the change is line-neutral: the session move
becomes one `std::exchange` line.

## Risks

- A tool whose deactivate legitimately needs the nested rebind would now see
  it deferred to the next refresh. Every refresh path calls `bindCanvas`, so
  the binding converges at the next refresh.
