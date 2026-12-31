## Context

The GCC job can restore a compatible master build tree. Clang 23 builds in a fresh directory. Both can benefit from reusing individual compiler outputs on later runs of a pull request.

## Goals / Non-Goals

Reduce repeated compilation, preserve both compiler configurations and measure actual reuse. Keep existing application behavior, test deadlines, full-cache save policy and dependencies.

## Decisions

- Retain compiler-aware sccache keys and GitHub ref scoping so compatible master objects remain visible. Saving whole pull request build trees would duplicate unrelated outputs.
- The first run on PR #2066 passed with sccache in read-only mode. GitHub reported a member with private membership as `CONTRIBUTOR`, so the public association could not establish repository access. Require matching head and base repository IDs and exclude bot authors and actors. For every eligible PR, query the author's repository permission and allow writes only for `write`, `maintain` or `admin`. Missing or failed lookups leave the cache read-only.
- Snapshot counters at the build boundary. A long Qt run can outlast an idle cache server, so a later query can lose the build's measurements.
- Limit cleanup to the closed pull request ref. Retry outstanding work in bounded batches and recheck closed status. Keep privileged operations independent of pull request code.

## Risks / Trade-offs

Additional entries compete for cache space. Report pressure, expire pull request entries on close, and tolerate unavailable metrics. A cache miss or unavailable service must leave normal builds and tests usable.
