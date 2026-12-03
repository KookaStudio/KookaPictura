## Context

The existing admitted Gallery renderer preserves the active layer and its surroundings. Its staging estimate covers the full input, and the warm active-layer path rejects reduced patches for spatially anchored Gallery filters. Outside admission, the current pane reads display tiles without sending filter kinds or parameters to a renderer.

## Decisions

Keep the admitted renderer and worker first. When they decline a new-stack request, use a fully covered, non-stale whole-document mip only when it represents the active Smart Object. Require one visible, document-sized root Smart Object in 8-bit RGB, an opaque crop, normal blending at full opacity and fill, and no active selection, masks, compositing modifiers, layer styles, stack reduction or enabled unsupported Smart Filter record. Re-edit and transient state retain the existing cache-read guard. Other contexts retain the explicit unavailable or current-image status.

Use mip scale for pixel-distance parameters. Keep the whole-image origin fixed across pan and zoom, and let the viewport clip the same filtered image. Render the visible pending stack in stored order on a temporary buffer with the existing Smart Filter kernel path. Limit the source to 512 pixels per edge and cumulative area to 2,097,152 pixel passes, with at most 16 pending effects. A refused effect declines the whole approximation. Render once after the existing debounce, so the latest controls determine the stack and no separate approximation job can land late. A successful approximation is labelled in the pane and can reuse its coverage while panning. Thumbnails keep their separate current-image seed and retry behavior.

## Risks and Trade-offs

Some filters depend on full-resolution position, neighboring pixels or scale. The whole-image mip anchors positional filters, and the approximation label describes the lower-resolution result. A partially ready mip cannot seed this preview. A ready composite is usable only under the single-target conditions above. Full-resolution execution still occurs through the normal OK command.
