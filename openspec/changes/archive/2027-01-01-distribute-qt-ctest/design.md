## Context

CTest can consume an already built runtime. The SDK and TIFF library paths must match across runners.

## Goals / Non-Goals

Reduce elapsed test time while preserving the CPU budget locally, test deadlines, the single build writer and cache policy.

## Decisions

Use a build attempt identifier for runtime, registration and result artifacts. Select the newest available attempt per shard within that build on partial reruns. Keep the required job name for aggregation. Continue collecting evidence after shard failures.

## Risks / Trade-offs

Four runners incur setup and transfer costs. Record wall time to the last shard including queue and transport from build start. Master additionally transfers a compressed full tree (about 1.29 GB in a recent cache archive) with a one-day lifetime to defer publication until tests succeed. PRs transfer only runtime and evidence. Cache upload failures remain nonfatal.
