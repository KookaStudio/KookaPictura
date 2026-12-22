## Context

Qt exposes panel tab rectangles in mirrored screen coordinates. The HDR preview can request full document resolution while rendering, including during slider edits.

## Decisions

- Convert panel tab coordinates to logical positions for comparisons and map the chosen insertion boundary to the screen.
- Keep the HDR scroll area left-to-right so its horizontal offset has the same meaning as in the document canvas.
- Resize the preview canvas immediately for synchronous zoom anchoring. Render immutable merge data and captured settings through the Qt thread pool. Use a dialog-owned future watcher to publish results on the GUI thread.
- Keep one render in flight and one requested revision and level. Discard outdated results and request the latest frame after the worker finishes. Keep only the displayed pixmap in the dialog.
- Give the worker shared ownership of the merge result. Closing the dialog cancels publication and allows a running render to release its own data.

## Risks and trade-offs

The previous preview can be temporarily scaled during an interaction. The latest preview still uses the resolution required by the viewport and zoom settings.
