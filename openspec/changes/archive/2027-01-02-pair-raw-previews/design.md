## Context

The Raw pane already has a detail cache for each rendering and a shared zoom field.

## Goals / Non-Goals

Expose the reference menu and two complete images while retaining manual zoom and all preview tools. Leave Raw processing unchanged.

## Decisions

Give each rendering a separate viewport and image rectangle. Use shared zoom and pan with the pointer mapped through the viewport where a gesture starts. Bound movement so both images stay in view. Use a standard popup beside the percentage field, including the 300% entry shown in the reference. Scrubby Zoom starts enabled and horizontal dragging scales around the press position.

## Risks / Trade-offs

A crop can change the aspect ratio. Fit must keep both frames complete without stretching either. Test off-centre navigation and image content with a nonuniform fixture.
