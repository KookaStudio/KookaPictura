## Why

#1239 exposes two gaps in cold diagnostics. A fully opaque local scene cannot be edited and reports can combine unrelated inputs or binaries.

## What Changes

Preserve the generated recipe, add a reversible opaque fallback for local documents, and identify workload content, direction, build and revision at collection. Include deferred rendering in application edit timings.

## Capabilities

### Modified Capabilities

- `compositing/cold-composite-responsiveness` covers both opt-in harnesses and comparison.

## Impact

Only profiling and test infrastructure change. Version 2 timings require new baselines. No editor feature coverage changes in ROADMAP.md or PARITY.md.
