## Why

Issue #2082 found that the long-lived release PR accounted for 5.64 GiB of 9.82 GiB of repository cache usage in one inventory. Compiler objects, Qt SDKs and Rust registries consumed most of its space. Repeated dry runs compete with active development and shared master caches.

## What Changes

- Make release PR compiler caches read-only and avoid redundant SDK and registry saves. Preserve release builds and trusted feature PR behavior.
- Keep the Windows backend guard effective on cold read-only runs.
- Replace event-based cleanup with twice-hourly scheduled discovery.
- Refine cache pressure diagnostics and cleanup priority for closed PRs.
- Keep the Qt development tree reusable across Cargo test-only profile changes.

## Capabilities

### New Capabilities

### Modified Capabilities

- `meta/ci-build-tree-cache` refines write scope, pressure handling and cache identity.
- `meta/release-build-hardening` covers read-only packaging and backend checks.

## Impact

CI, packaging workflows, shared bundle actions, cache tooling and contributor guidance change. Flatpak retains its own cache lifecycle. No application changes or new dependencies.
