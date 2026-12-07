# Design

## Context

`PicturaMainWindow::refreshLayerEdges` caches the active layer's content rect
and pushes it to every canvas for the document; `ImageView::paintLayerEdges`
draws it as a dashed border. A type edit session hides the edited layer and
shows the engine's preview through the type overlay, so the layer's content
bounds still describe the pre-edit text.

## Goals / Non-Goals

**Goals:**

- Suppress the used-character bbox for the document whose type session is
  active, and only while it is active.
- Bring it back at the committed text as soon as the session ends.
- Keep the existing caching and Move-preview behaviour intact.

**Non-Goals:**

- Changing the type overlay, the layer preview, or the committed layer.
- Suppressing Layer Edges for other documents or other tools.
- Changing what the outline represents outside a type session.

## Decisions

### D1. Decide suppression in `refreshLayerEdges`

The main window already owns the tool controller and the document list, so
`refreshLayerEdges` can ask `tools_->textSession()->textActive()` and compare
`tools_->view()` with the document's view. When they match, it stores an empty
edge cache for the document and sets every canvas's outline empty, then
returns. This keeps one writer for the outline and leaves the Move-preview
translation untouched.

### D2. Refresh on the session boundary

The type tool already emits `ToolController::textEditingChanged` from
`beginSession` and `endSession`. Connecting it to a loop over the documents
that calls `refreshLayerEdges` hides the outline at once when the session
starts and restores it when the session ends, instead of waiting for the next
canvas present. The empty cache geometry ensures the outline is recomputed when
the session ends even if the canvas revision happens to match.

## Risks / Trade-offs

- The commit runs `endSession` before the engine re-sets the layer, so the
  outline can briefly reflect the old text before the commit's present lands.
  The final outline is correct and the session no longer blocks it.
- Querying the tool controller from the view-refresh path couples the two, but
  both already live on the main window and the query is a cheap pointer check.

## Migration Plan

Change `refreshLayerEdges`, wire the signal, add the Qt test, then build and run
the type and view-menu suites. Rollback is a source revert; no stored data or
public API changes.
