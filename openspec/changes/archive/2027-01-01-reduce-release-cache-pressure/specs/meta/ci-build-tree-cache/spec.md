## MODIFIED Requirements

### Requirement: Cache identity changes only for incompatible build inputs

A change to the toolchain, Qt, compiler, CMake, Ninja, lockfile, build-relevant Cargo manifest inputs, build-graph source lists, bridge-source list, build script, cache schema, profile, or configure flags SHALL change the restore prefix. An ordinary source content edit or a change limited to the workspace Cargo test profile SHALL NOT change it.

#### Scenario: a build-input change invalidates prior entries [cbt_key_invalidation]

- **WHEN** one of the incompatible build inputs changes
- **THEN** prior entries do not match the new restore prefix

#### Scenario: Test-only profile changes [test_profile]

- **WHEN** only the workspace Cargo test profile or one of its package overrides changes and no other profile inherits it
- **THEN** the Qt development build can restore the same tree

### Requirement: Reuse compiler objects within the correct trust boundary

CI SHALL warm the GCC configuration without precompiled headers on master. Compiler objects SHALL remain specific to compatible compiler inputs. Jobs SHALL retain Cargo registry reuse and master cache fallback. Among pull requests, only trusted contributors working on non-release PRs in the same repository MAY save new Rust and C++ sccache objects, scoped to the pull request. CI SHALL keep full Cargo and CMake cache saves disabled on pull requests.

#### Scenario: Warm the GCC configuration [warm]

- **WHEN** master builds the Qt jobs
- **THEN** the GCC job populates compatible objects for later builds while retaining registry reuse

#### Scenario: Trusted pull request receives a new commit [trusted]

- **WHEN** a trusted same-repository contributor pushes a feature change
- **THEN** CI can reuse compatible objects from master and earlier runs of this pull request and save new objects without saving full build trees or Cargo targets

#### Scenario: Untrusted pull request [readonly]

- **WHEN** a fork or untrusted contributor triggers CI
- **THEN** compiler caches remain read-only

#### Scenario: Release PR cache access [release_pr]

- **WHEN** CI builds the release-please PR
- **THEN** compiler caches are read-only even for trusted authors and Qt SDK caching is disabled

### Requirement: Manage pull request cache usage

CI SHALL report available repository cache usage and eviction pressure without blocking tests. Under pressure, cleanup SHALL prioritize reclaiming space from closed PRs. Cleanup SHALL run only on a schedule at minutes 07 and 37 each hour from trusted master code, recheck closed status before each deletion and target only entries for the exact closed pull request ref and SHALL preserve shared caches and other pull requests' entries.

#### Scenario: Repository cache pressure [pressure]

- **WHEN** CI queries repository cache usage
- **THEN** the report shows available usage and pressure indicators and tolerates missing data

#### Scenario: Closed or merged pull request [cleanup]

- **WHEN** a scheduled sweep encounters a closed or merged pull request
- **THEN** cleanup removes only caches scoped to that pull request and leaves unrelated entries intact

#### Scenario: Scheduled discovery [schedule]

- **WHEN** the twice-hourly workflow runs
- **THEN** it uses the trusted master script and advances rotating discovery every half hour without a pull request event

#### Scenario: Prioritize closed entries [priority]

- **WHEN** bounded cleanup runs under pressure
- **THEN** it prioritizes reclaimable PR entries and preserves shared and open PR caches
