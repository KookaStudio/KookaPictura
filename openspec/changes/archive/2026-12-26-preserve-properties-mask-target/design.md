## Decisions

A layer path can be reused. A content stamp changes during codec edits. Imported and newly created layers can lack persistent PSD IDs. Keep an in-memory layer identity through snapshot clones and in-place edits. Assign a distinct identity to copied layers and descendants. Keep cache invalidation, equality and persistence unchanged.

When the selected mask disappears or moves, use the existing Layers selection path to reconcile the thumbnail and edit target. Preserve the transform veto. Use the existing renderer for combining raster and vector coverage.

## Risks

Selecting a target synchronously triggers refresh. Resolve the page before requesting a fallback to avoid repeated requests. Protect shape geometry and preserve keyboard navigation.
