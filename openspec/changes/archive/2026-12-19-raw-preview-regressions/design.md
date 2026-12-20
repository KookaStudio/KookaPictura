# Design

## Context

The preview's tools use normalized positions on the rendered image. Document crop moves the canvas origin and preserves off-canvas layer pixels. DNG previews can have multiple primary sizes or separate alternate renderings.

## Goals / Non-Goals

Keep crop and adjustment gestures in register with the visible preview, and preserve the current canvas geometry entry points. Keep the existing DNG directory and payload preservation model.

## Decisions

- Set the Straighten correction from the drawn reference angle. Compose later crop gestures into the current normalized crop.
- Stage document geometry and pixel changes together. Reframe the local tool positions from the crop shown in the preview into the transformed layer bounds. Store the revised pixel settings on the Smart Filter after consuming document geometry. Clear geometry when prefilling from older committed filters.
- Identify each primary reduced JPEG by its TIFF role and compression. Keep the existing thumbnail selection rule. Preserve alternate and auxiliary directories, and add a medium JPEG when no primary JPEG exists.

## Risks / Trade-offs

The dialog and document resamplers retain their existing interpolation. Tests pin visible adjustment placement and replay behavior.
