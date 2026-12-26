## Context

The 24 supplied captures define layout and relative spacing. [Adobe mask guidance](https://helpx.adobe.com/photoshop/desktop/create-masks/layer-masks/mask-layers-with-vector-masks.html) describes vector selection, enablement, density and feather. [Adobe adjustment guidance](https://helpx.adobe.com/photoshop/desktop/adjust-color/color-corrections/adjust-image-color-and-tone.html) describes the adjustment editing workflow.

[Julieanne Kost’s Photoshop feature overview](https://jkost.com/blog/2019/11/adobe-announces-updates-and-new-features-for-photoshop.html) shows Document properties when no layers are selected. Canvas, rulers, grids, guides and quick actions belong there. Selecting a pixel layer exposes transforms and alignment. The requested Background state also opens Document. A closed document has neither context.

[Adobe’s vector mask instructions](https://helpx.adobe.com/photoshop/desktop/create-masks/layer-masks/mask-layers-with-vector-masks.html) distinguish editing the path from adjusting its coverage. Use the current path when adding a vector mask and keep density, feather and enablement on the mask page. [Adobe’s adjustment and fill layer instructions](https://helpx.adobe.com/uk/photoshop/desktop/create-manage-layers/color-adjustment-fill-layers/use-layer-masks-to-target-adjustment-or-fill-layers.html) place Color Range under Masks. Sampling colors and setting Fuzziness determine the mask pixels on acceptance. This requires a mask-specific destination separate from Select > Color Range.

## Goals / Non-Goals

Fit a roughly 280 px dock with keyboard access, readable controls and one scrolling body. Retain the application's icons and theme. Unsupported operations stay visibly disabled.

## Decisions

Keep the target resolver, edit commit and thumbnail signals. Separate the Masks header from selectors within the page. Display shape geometry through the vector controls and guard destructive commands. Use contextual sections for the document and pixels. Restrict compact adjustment styling to Properties.

## Risks / Trade-offs

Font metrics and translations vary. Exercise actual controls and compare representative offscreen captures. No claim of exact Adobe rendering.
