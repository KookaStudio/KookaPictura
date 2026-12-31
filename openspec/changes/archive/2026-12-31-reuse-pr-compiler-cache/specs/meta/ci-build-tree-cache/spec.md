## ADDED Requirements

### Requirement: Reuse compiler objects within the correct trust boundary

CI SHALL warm the Clang 23 PCH and GCC no-PCH configurations on master. Compiler objects SHALL remain specific to compatible compiler inputs. Jobs SHALL retain Cargo registry reuse and master cache fallback. Among pull requests, only trusted contributors working in the same repository MAY save new Rust and C++ sccache objects, scoped to the pull request. CI SHALL keep full Cargo and CMake cache saves disabled on pull requests.

#### Scenario: Warm both compiler configurations [warm]

- **WHEN** master builds the Qt jobs
- **THEN** both compiler configurations populate compatible objects for later builds while retaining registry reuse

#### Scenario: Trusted pull request receives a new commit [trusted]

- **WHEN** a trusted same-repository contributor pushes a change
- **THEN** CI can reuse compatible objects from master and earlier runs of this pull request and save new objects without saving full build trees or Cargo targets

#### Scenario: Untrusted pull request [readonly]

- **WHEN** a fork or untrusted contributor triggers CI
- **THEN** compiler caches remain read-only

### Requirement: Report compiler cache activity without affecting tests

Both Qt jobs SHALL capture sccache statistics after compilation and before CTest, report Rust and C++ separately, and distinguish missing data from measured zero activity. Reporting failures SHALL preserve build and test outcomes.

#### Scenario: Statistics available [snapshot]

- **WHEN** a Qt build completes and sccache reports language counters
- **THEN** CI captures them before CTest and reports separate Rust and C++ activity

#### Scenario: Unavailable measurements [missing]

- **WHEN** the snapshot is missing or unreadable
- **THEN** CI reports unavailable measurements and continues normal test handling

### Requirement: Manage pull request cache usage

CI SHALL report available repository cache usage and eviction pressure without blocking tests. On close or merge, cleanup SHALL target only entries for the exact closed pull request ref and SHALL preserve shared caches and other pull requests' entries.

#### Scenario: Repository cache pressure [pressure]

- **WHEN** CI queries repository cache usage
- **THEN** the report shows available usage and pressure indicators and tolerates missing data

#### Scenario: Closed or merged pull request [cleanup]

- **WHEN** a pull request closes with or without a merge
- **THEN** cleanup removes only caches scoped to that pull request and leaves unrelated entries intact
