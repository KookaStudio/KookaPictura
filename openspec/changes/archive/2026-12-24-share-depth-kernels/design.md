# Design

## Context

The public APIs validate different storage layouts. PixelBuffer uses parallel byte-plane helpers while Samples maps RGB through unit f64 and preserves extra planes. The two paths currently repeat color validation, Selective Color integer conversions and tonal formulas.

## Goals / Non-Goals

Keep one implementation for each mirrored pointwise adjustment. Retain the distinct histogram algorithms, curve/table resolutions, local Shadows/Highlights and CMYK ink processing. No support or precision policy changes.

## Decisions

- Borrow either validated storage type through a private adapter. Forward traversal to existing plane helpers to retain byte parallelism and avoid allocating or copying full images.
- Use unit triples for HSL and native math. Expose byte scale where rounding or intermediate operations require it, including gray before tint and the integer Selective Color calculation. Converting every result through a byte temporary would lose native precision.
- Share tonal scalar formulas while retaining byte lookup tables for expensive per-channel operations. Keep linear Exposure on float samples.

## Risks / Trade-offs

- Changing floating-point operation order can move half values across a rounding threshold. Pin explicit byte and native examples and retain unchanged oracle tolerances.
- Identity operations could clip extended float values during conversion. Preserve early returns and test untouched samples.

## Migration Plan

Ship the internal changes together. Reverting the patch restores the old implementation without migrating user data.
