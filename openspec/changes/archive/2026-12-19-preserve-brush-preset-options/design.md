## Context

The New Brush path writes a brush's sampled coverage and settings into a native Brushes row. The picker reads that same row when a user selects it.

## Goals

- Preserve the brush's shape and the user's save options.
- Preserve the selection behavior of older preset rows.

## Decisions

Store generated coverage at the sample's native size, within the existing
2,500-pixel limit, with neutral angle and roundness. Store the brush tip's
angle, roundness, and spacing separately and apply them to both newly generated
and existing sampled coverage when painting.

Record diameter for a size-capturing preset. Use a native-only marker for a
preset that keeps the current diameter so older rows with an implicit sample
diameter retain their behavior. The sample's longer dimension continues to
drive Use Sample Size.

Use an optional native tool settings descriptor for opacity, flow, and blend
mode. Read its fields only when present and keep the existing independent
color option.

## Risks

The sampled rasterizer may round edge pixels differently from a procedural dab.
Compare orientation and brush extents with room for pixel quantization.
