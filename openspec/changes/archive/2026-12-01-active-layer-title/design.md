## Context

The main window constructs its title from the document name, optional proof setup, and application name. Layer selection has a separate panel signal, and document edits flow through the normal refresh path. Layer paths may refer to nested layers and groups.

## Goals / Non-Goals

- Show the current active layer's actual name, including nested layers and groups, and keep it current across document and layer changes.
- Preserve the existing proof and application title components; do not infer verified Adobe formatting.
- Leave the title without a layer component if there is no active layer or document.

## Decisions

Resolve the active path against document layer data rather than treating the path as a name. Compose the layer component in the existing title function and invoke that function on selection changes as well as existing document refreshes. Use a lightweight lookup if the current bridge lacks one; do not generate thumbnails to obtain the name. Test selection, rename, switching documents, empty selection, and proof preservation through the Qt shell.

## Risks / Trade-offs

Selection and document change signals may arrive in different orders; tests must exercise the actual UI flows and verify the resulting title. Exact Photoshop punctuation is unspecified, so the presentation is an implementation choice.

Use the document's selection anchor when multiple layers are selected; an empty anchor means no active layer. Each floating or tiled window uses its own document's anchor even when that document is inactive. Keep document tab labels unchanged. Ensure history restore updates affected window titles after restoring name or target.
