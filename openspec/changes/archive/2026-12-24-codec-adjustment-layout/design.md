# Design

## Context

The render editor's Field, Spec, layout, read and write repeat codec knowledge. The public editor transports values as f64, including checks, choice indices and packed RGB. The codec already has typed adjustments and access to preserved blocks. The editor also uses render-owned preset resources.

## Goals / Non-Goals

Keep the public editor and history-facing titles stable. Preserve the existing distinction between reset values and new-layer defaults. Leave decoder dispatch and allocation policy to #1853. Do not expand editability or change file formats.

## Decisions

1. Place typed field definitions beside codec layer-content decoders. Share record strides, descriptor keys, scalar representation and conversion helpers between decoder reads and edits. Decoders can use these directly without constructing editor pages. Moving a duplicate offset table across crates alone would retain the drift risk.
2. Resolve a schema from the decoded variant, source block and document mode. Expose ordered metadata and typed values or operations while keeping raw locations private. Convert to the existing public editor representation at the render boundary. Supply preset names and current selection from render to avoid a reverse dependency.
3. Patch a copy and retain decode validation for cross-field constraints. Rebuilding every block from the typed adjustment could discard opaque data. Route mode switches, presets and curve edits through dedicated operations using existing encoders. Keep Hue/Saturation band access in the codec and preserve its full reset behavior.

## Risks / Trade-offs

- A shared read/write mistake could pass a round trip. Capture expected controls before migration and compare edits against independently specified bytes, descriptor items and decoded channels.
- Availability varies by version and mode. Include short Levels blocks, both Photo Filter versions, compact and expanded Shadows/Highlights and RGB, Gray-output and CMYK mixer pages.
- A generic scalar conversion can lose precision or special markers. Exercise gamma hundredths, Exposure precision, RGB scaling and Hue/Saturation Colorize explicitly.

## Migration Plan

Add fixture tests first, introduce shared codec accessors, then replace render tables in the same change. Reverting the change restores the prior implementation without a data migration.
