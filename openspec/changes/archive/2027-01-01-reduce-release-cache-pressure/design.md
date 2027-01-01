## Context

A release PR can stay open through many commits. Closed-PR cleanup alone cannot reclaim those entries during that period.

## Goals / Non-Goals

Limit duplicate cache writes without dropping build or smoke coverage. Preserve real releases, shared caches and trusted feature PR reuse. Leave Flatpak and open cache entries alone.

## Decisions

- Identify the release branch before looking up contributor permissions. Set read-only compiler access directly for packaging PR runs because they run in separate workflows.
- Disable automatic Qt SDK caching on release dry runs and prevent Rust registry saves while keeping restore support. Keep the existing SDK installation steps.
- On Windows, require evidence of a backend lookup on cold read-only builds and reject reported errors. Preserve the warning-only policy for release publication.
- Ignore test-only Cargo configuration in the Qt development cache identity. Preserve other build inputs.
- Schedule sweeps at minutes 07 and 37 UTC each hour. Advance discovery by half-hour slots. Use only the master script and check closed status before each deletion. A closed PR may wait several sweeps for cleanup.
- Prioritize closed PR cleanup under cache pressure while retaining bounds and exact ref checks.

## Risks / Trade-offs

A cold SDK download can add time. Repository pressure estimates can be incomplete. Missing quota data must stay distinguishable from measured capacity. Release dry runs still test the shipped packages.
