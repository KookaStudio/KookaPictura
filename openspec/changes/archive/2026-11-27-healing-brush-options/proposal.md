# Proposal

## Why

The healing options currently expose only Type and Aligned, and the engine silently treats every document as 8-bit RGBA. Users cannot choose the documented sampling and blending behavior or safely heal other document formats.

## What Changes

- Expose Healing Brush Mode, Sampled/Pattern source, pattern picker, sampling scope and Ignore Adjustment Layers; expose Spot Healing Mode and Sample All Layers.
- Apply these choices to the source and final stroke, preserving one undo step and selection constraints.
- Refuse 16/32-bit healing visibly, and process supported 8-bit document color modes without implicit RGB conversion. Temporarily refuse different-mode cross-document sources, including grayscale, and native non-RGB composite scopes, patterns and non-Normal modes until their channel semantics are established.
- Integrate with the shared Clone Source transform and preserve Healing Brush Alt-click precedence.

## Capabilities

### New Capabilities

### Modified Capabilities

- `tools/healing-brushes`: healing options, source sampling and document-format behavior.

## Impact

Healing options UI and handlers, Rust bridge and healing engine, composited source and pattern access, and automated engine and Qt tests. No new dependencies.
