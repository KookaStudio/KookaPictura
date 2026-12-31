# Design

## Context

[Adobe’s January 2026 release overview](https://helpx.adobe.com/photoshop/desktop/whats-new/whats-new-in-adobe-photoshop-on-desktop.html) introduces the combined adjustment. [Adobe’s workflow](https://helpx.adobe.com/uk/photoshop/desktop/create-manage-layers/color-adjustment-fill-layers/adjust-contrast-with-clarity-and-dehaze.html) shows a Layers menu entry and signed Properties sliders for midtone contrast and haze.

## Goals / Non-Goals

Support reversible edits, masks, history and reopening. The scope excludes a destructive Image command, GPU acceleration and exact Adobe pixel matching.

## Decisions

Use the shared layer catalogue after Light and standard integer slider fields. Adopt Pictura Raw’s ±100 scale. Store version 1 and two signed values under a private PSD/PSB key following the Light precedent. Preserve unknown payloads.

Use a luminance S-curve for Clarity with greatest contrast change near midgray. Dehaze adjusts the black point and contrast. Both operate on the composited backdrop in the shared byte and native CPU paths. Pictura Raw can blur a whole image and Shadows/Highlights can read the original pixel layer. An adjustment layer receives only a region of the stack below it. A blur would require neighboring pixels for every band, column and dirty rectangle, with cumulative borders across stacked adjustments. Pointwise math keeps independently rendered regions consistent.

## Risks / Trade-offs

Clarity approximates midtone definition without spatial detail extraction. Dehaze does not infer atmospheric depth. Photoshop editability is unverified. External readers may display only the merged preview when present or ignore this layer entirely.
