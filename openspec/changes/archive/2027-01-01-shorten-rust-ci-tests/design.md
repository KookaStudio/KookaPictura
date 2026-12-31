## Context

The renderer-only invocation detects accidental oracle dependencies hidden by workspace feature unification. Running both suites in one job serializes builds and overwrites the first report.

## Goals / Non-Goals

Preserve test selection, external oracles, local commands and release settings. Reduce elapsed CI time and repeated fixture work.

## Decisions

- Keep two independent runners with the existing required test result aggregating their outcomes. Reuse shared setup, preserving separate target cache keys and master-only saves.
- Collect Cargo HTML timings through nextest to avoid an extra compilation pass.
- Restrict dependency optimization to compression in the test profile. Prepare repeated tile data in test code only.

## Risks / Trade-offs

Parallel runners may increase total CPU minutes. Independent reports expose that cost and the slower suite. Cache misses must still run the complete checks.
