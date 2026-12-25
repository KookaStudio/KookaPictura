# Design

## Context

The backend writes the result of `mode_id` into a parameter buffer. The WGSL `blend` function handles whole-RGB modes and sends other modes to `sep`, whose default currently supplies Normal. Fill also compares mode numbers. The integration suite owns a separate list.

## Goals / Non-Goals

Keep the parameter layout and shader source static. Preserve the existing formulas, group routing, eligibility and CPU fallback. Leave adjustment and stroke dispatch alone.

## Decisions

- Use one declarative Rust macro invocation with a variant, numeric ID, route and WGSL body per canonical mode. Expand an exhaustive match, the parity slice and static WGSL fragments with `concat!` and `stringify!`. This keeps the shader a constant string without a build script or runtime formatting. Keep the existing ID order and spell out PassThrough as an alias of Normal and Dissolve as the zero sentinel outside the canonical list.
- Emit explicit scalar and RGB cases, with Normal returning the source. Generate named WGSL constants for Fill comparisons so the same IDs also reach those helpers. Keep the generated slice available through the GPU module as a hidden public constant for the separate integration crate. This avoids compiling the source twice.
- Scan only the two dispatch bodies in the final shader. Compare the full list of numeric cases per route against the expected Rust mappings, retaining duplicate counts. An aggregate count would miss swapped routes. Mutate copies of the shader in unit tests to prove fallback and unrelated branches cannot mask missing coverage.

## Risks / Trade-offs

- A scan depends on the generated WGSL syntax. Normalize whitespace, bound the two functions explicitly and fail on unrecognized cases.
- Structural checks cannot verify formulas. Keep the existing device-backed one-LSB comparison for every canonical mode and preserve Fill regression coverage.
- The GPU feature gates the shader. Device-free checks run with this feature enabled and require no Vulkan adapter.

## Migration Plan

Ship the table, shader and tests together. Reverting the change restores the prior dispatch with no persisted data migration.
