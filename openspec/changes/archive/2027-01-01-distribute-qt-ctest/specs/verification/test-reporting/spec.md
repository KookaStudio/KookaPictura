## ADDED Requirements

### Requirement: Distribute the Qt test runtime

CI SHALL use one shared build and self-test stage and run every registered Qt CTest entry exactly once across four standard Ubuntu runners without fail-fast cancellation. Local execution SHALL retain the existing default.

#### Scenario: Portable runtime [runtime]
- **WHEN** the Qt build succeeds
- **THEN** CI transfers a runtime that preserves executable modes, Qt dependencies, test fixtures and registration without recompilation

#### Scenario: Balanced assignments [partition]
- **WHEN** CTest entries are assigned using measured durations
- **THEN** four deterministic disjoint groups cover the registration including new entries

#### Scenario: Local execution [local]
- **WHEN** a caller uses the existing local command
- **THEN** the executor still builds and runs CTest locally as requested

### Requirement: Aggregate the distributed results

The qt-headless gate SHALL combine the original registration, self-test and shard evidence, publish timings through the last shard and reject any incomplete execution.

#### Scenario: Complete report [merge]
- **WHEN** all four groups finish
- **THEN** the gate publishes merged Qt and CTest XML and timings

#### Scenario: Incomplete execution [failure]
- **WHEN** an expected producer fails or skips, or a report is missing, duplicated or invalid
- **THEN** the required gate fails and retains available evidence

#### Scenario: Partial rerun [retry]
- **WHEN** only failed jobs rerun
- **THEN** the gate selects the latest results for each group from the same build

## MODIFIED Requirements

### Requirement: One shared Qt execution implementation

CI and local verification SHALL use `scripts/test-report.sh` as the single Qt
execution implementation. The script SHALL own optional configuration, staged
builds, self-test captures, stale-result cleanup, CTest selection, missing-report
validation, and reporter invocation. Workflow-only setup SHALL remain in the CI
adapter. Rust nextest SHALL remain a separate stage and SHALL NOT overlap the Qt
build, self-test, or CTest stages in this change.

#### Scenario: CI delegates Qt execution [qe_ci_shared]

- **WHEN** the CI Qt job configures, builds, self-tests, runs CTest, and reports Qt results
- **THEN** it invokes the shared `scripts/test-report.sh` stages across build, test runners and aggregate reporting and does not duplicate that ordering in YAML

#### Scenario: the local full gate delegates Qt execution [qe_local_adapter]

- **WHEN** `scripts/verify-full.sh` runs
- **THEN** it reaches the shared Qt executor through `scripts/verify-fast.sh` with configure and build enabled, and performs no separate CMake build

#### Scenario: nextest stays separate [qe_nextest_separate]

- **WHEN** the shared script runs its default local mode
- **THEN** nextest finishes as its own stage before Qt configuration, builds, self-tests, or CTest begin
