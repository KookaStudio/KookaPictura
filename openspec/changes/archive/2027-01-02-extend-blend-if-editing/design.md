# Design

## Context

The [Adobe range controls](https://helpx.adobe.com/photoshop/desktop/create-manage-layers/apply-layer-effects/use-advanced-blending-options.html) use Gray or a document channel for source and backdrop. [Pass Through](https://helpx.adobe.com/photoshop/desktop/create-manage-layers/apply-layer-effects/set-layer-opacity-and-blending-modes.html) lets children blend with external layers.

## Goals / Non-Goals

Extend the existing split sliders, preview and PSD persistence to layered CMYK, Lab and pass-through groups. Flat modes, Channels Include, color management and group routing rules stay unchanged.

## Decisions

Use the visible document mode even when the working buffer is RGB. Gray uses existing luma. Project RGB into the codec's inverted CMYK convention using full black generation, or Lab lightness and offset a/b. Ignore extra channel groups during rendering and preserve them when editing.

For a non-default gate snapshot the group entry canvas, sharing the knockout snapshot. Render children in place. Evaluate This Layer on that result and Underlying Layer on the snapshot. Interpolate premultiplied color and alpha and restore coverage when fully excluded. This preserves backdrop access for Multiply and adjustments. Isolating the group would change their results.

## Risks / Trade-offs

These are approximations without a CS6 pixel oracle. Projection cannot recover original ink separation or out-of-gamut Lab values. Each gated group needs one entry canvas for the render region. Default ranges avoid this cost.
