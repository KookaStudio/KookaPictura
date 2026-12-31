## ADDED Requirements

### Requirement: Publish distributed Qt caches only after success

Only master SHALL transfer the full build tree for cache publication. The aggregate job SHALL save the tree only after successful build and tests. Cache service failures SHALL remain nonfatal.

#### Scenario: Cache publication [publish]
- **WHEN** the distributed build completes
- **THEN** pull requests never transfer the full tree and only a successful master run can publish it

## MODIFIED Requirements

### Requirement: The Qt headless build tree is cacheable as one incremental unit

The `qt-build` job SHALL restore the complete CMake build tree as one cache unit. The unit SHALL include Corrosion's Cargo build and target output, generated cxx-qt headers, moc and autogen output, FetchContent sources, Ninja state, and the application and Qt Test executables. Cache identity SHALL cover the runner image and architecture, Rust and C++ toolchains, Qt installation, CMake, Ninja, Cargo lockfile and manifests, build-graph inputs, Cargo profile, and configure flags.

#### Scenario: a compatible warm tree is restored [cbt_cache_contents]

- **WHEN** a run has the same cache identity as a saved default-branch tree
- **THEN** CI restores the CMake, Corrosion, generated, moc, autogen, FetchContent, Ninja, application, and Qt Test outputs together

#### Scenario: ordinary source content does not invalidate the tree [cbt_source_same_key]

- **WHEN** a pull request changes Rust, C++, bridge, or Qt Test source content without changing the build graph or cache identity
- **THEN** the run uses the same restore prefix and Ninja decides which outputs to rebuild

### Requirement: Only the default branch saves and one writer owns the tree

CI SHALL submit a build-tree cache save only for runs on `master`. Pull requests and manual non-default runs SHALL restore without saving. A quota refusal SHALL be reported and SHALL NOT fail an otherwise successful build. The `qt-build` job SHALL have one build writer, with configuration and build before test distribution. The qt-headless gate SHALL create the manifest and save only after tests succeed. Cache keys SHALL be unique per successful default-branch run while retaining a stable restore prefix.

#### Scenario: a pull request restores but does not save [cbt_pr_no_save]

- **WHEN** CI runs the Qt pipeline for a pull request
- **THEN** it can restore a compatible default-branch entry and does not save a new entry

#### Scenario: a successful default-branch run submits one save [cbt_master_save]

- **WHEN** all Qt build and test steps succeed on `master`
- **THEN** CI submits one uniquely keyed save under the stable restore prefix, records whether quota accepted it, and keeps the build result independent of a quota refusal

#### Scenario: no concurrent writer mutates the tree [cbt_single_writer]

- **WHEN** the Qt pipeline configures, builds, tests, and saves its tree
- **THEN** no second build or cache writer in the pipeline mutates the same tree
