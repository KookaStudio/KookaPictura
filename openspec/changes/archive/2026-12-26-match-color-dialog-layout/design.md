## Context

The supplied screenshot places Image Options inside Destination Image, with Image Statistics underneath and a narrow action column. [Adobe's Match Color guide](https://helpx.adobe.com/photoshop/desktop/adjust-color/selective-color-adjustments/match-color-between-two-images.html) confirms that None uses the target, Merged uses the composite, and source sampling, target sampling and application have separate selection controls.

## Decisions

Use Qt layouts with an initial client area around 460 by 535 logical pixels, allowing for native window decorations and larger fonts. Retain the existing sliders and spin boxes for keyboard input and preview signals. Use the document preview for Merged and sample just the chosen layer at its document position for a layer source. Keep the original target thumbnail during preview. A statistics file has no image.

## Risks

Long document names can push controls outside the dialog. Let controls stretch and provide the full target text on hover. Avoid regenerating thumbnails on every slider tick.
