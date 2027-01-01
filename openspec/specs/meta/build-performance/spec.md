# meta/build-performance Specification

## Purpose
Keeps the local development build fast — linker, per-source optimization, link
concurrency, and moc compilation — while leaving release artifacts and
observable application behavior unchanged.

## Requirements

### Requirement: Development C++ links use mold when available

The CMake configure SHALL select `mold` as the C++ linker on ELF platforms
(Linux and FreeBSD) when a `mold` executable is found and the compiler accepts
`-fuse-ld=mold`. When mold is not usable it SHALL fall back to `lld` when the
compiler accepts it, and otherwise to the compiler's default linker. macOS and
Windows SHALL keep their native linker. An explicit linker choice supplied by
the user SHALL take precedence over all of these. When that explicit choice is
a `-fuse-ld=` in the cached linker flags and mold is installed and accepted,
the configure SHALL print a warning that names the cached flag and the
`cmake -U CMAKE_EXE_LINKER_FLAGS -U CMAKE_SHARED_LINKER_FLAGS` command that
clears it, so a build tree configured before the mold preference does not keep
an older linker without saying so. The warning SHALL be printed once per build
tree and cached flag value, so a deliberate choice is not warned about on every
configure. Every fallback path SHALL configure and link successfully. The Cargo
linker configuration SHALL remain `lld`, because a pinned `-fuse-ld=mold` has
no automatic fallback.

#### Scenario: mold is installed [bp_mold]

- **WHEN** the project is configured on an ELF platform where `mold` is on `PATH` and the compiler accepts it
- **THEN** the generated C++ link commands use mold

#### Scenario: mold is absent [bp_mold_fallback]

- **WHEN** the project is configured on an ELF platform where `mold` is not on `PATH`
- **THEN** configuration succeeds and the C++ link commands use lld when it is usable, otherwise the compiler default

#### Scenario: an explicit linker choice wins [bp_mold_override]

- **WHEN** the user configures with an explicit linker selection while mold is also installed
- **THEN** the explicit selection is used and mold is not substituted

#### Scenario: a cached linker flag that masks mold is reported once [bp_mold_masked_warning]

- **WHEN** a build tree whose cached linker flags carry `-fuse-ld=lld` is reconfigured on an ELF platform where mold is installed and accepted, and then reconfigured again with the same cached flag
- **THEN** both configures keep lld, the first prints a warning naming the cached flag and the `-U` command that clears it, and the second prints no warning

#### Scenario: non-ELF platforms keep the native linker [bp_mold_platform]

- **WHEN** the project is configured on macOS or Windows
- **THEN** no `-fuse-ld` flag is added and the platform linker is used

### Requirement: Development compile settings are cheaper for known-heavy units

In an optimized development configuration (`BUILD_TESTING` on with Release or
RelWithDebInfo), `filter_commands.cpp` SHALL compile at `-O1` with GCC, Clang,
or AppleClang, and each Qt Test translation unit SHALL compile at `-g1` with
those compilers. Release packaging and a Debug configure SHALL keep the normal
configuration's optimization and debug settings for the same sources.

#### Scenario: heavy command sources compile at O1 [bp_cheap_tu]

- **WHEN** an optimized development build compiles `filter_commands.cpp` with GCC, Clang, or AppleClang
- **THEN** its compile command carries `-O1`

#### Scenario: Qt Test units compile with reduced debug info [bp_test_debug]

- **WHEN** a development build compiles a Qt Test translation unit with GCC, Clang, or AppleClang
- **THEN** its compile command carries `-g1` rather than full `-g`

### Requirement: Concurrent link steps are bounded

When the Ninja generator is used, the build SHALL cap concurrent link steps with
a job pool of at most four, so a highly parallel compile does not run an
unbounded number of large links at once. Compilation SHALL remain governed by
the build's parallel level.

#### Scenario: links run in a bounded pool [bp_link_pool]

- **WHEN** the generated Ninja build is inspected
- **THEN** link edges reference a link job pool with a depth of at most four

### Requirement: Generated moc output compiles with its own translation unit

Each QObject header that has a same-named `.cpp` SHALL have that `.cpp` include
the generated `moc_<header>.cpp`. A QObject header with no same-named `.cpp`
SHALL have its generated moc included from one of the `.cpp` files that includes
the header. The shell target's `mocs_compilation.cpp` SHALL contain no moc
output. A change to a QObject header SHALL recompile the translation unit that
includes its moc, not a central moc compilation unit.

A repository check SHALL enforce the ownership mechanically and SHALL run from
`scripts/verify-fast.sh` and the guards workflow, so the nine headers whose moc
output currently lands in the central unit cannot regress.

#### Scenario: moc files are included by their own units [bp_moc_includes]

- **WHEN** the C++ sources are inspected after the change
- **THEN** every matching QObject `.cpp` includes its `moc_<header>.cpp`, the header without a same-named `.cpp` has its moc included from one of its consumers, and `mocs_compilation.cpp` contains no moc include

#### Scenario: a header edit stays local [bp_moc_incremental]

- **WHEN** one QObject header changes and the project is rebuilt
- **THEN** the build recompiles that header's moc-owning translation unit and does not recompile a central moc compilation unit

#### Scenario: a missing moc owner fails the check [bp_moc_guard]

- **WHEN** a QObject header's same-named `.cpp` omits its `moc_<header>.cpp` include, or a QObject header without a same-named `.cpp` has no consumer that includes its moc
- **THEN** the repository check fails and names the header and the translation unit it expected to own the moc

### Requirement: QMAKE is stable across CMake and direct Cargo invocations

Every cargo invocation — the one the CMake build drives, a bare `cargo build`,
`cargo clippy`, `cargo nextest`, and rust-analyzer's flycheck — SHALL observe
a `QMAKE` value that does not change between the invocations that share a
build tree, so the cxx-qt build script's
`rerun-if-env-changed=QMAKE` fingerprint does not change between them. The
local verification scripts SHALL NOT export a `QMAKE` of their own, and the
helper script that did SHALL be removed. The value SHALL be one the cxx-qt
build script can run: it runs qmake with a cleared environment, where a bare
name is not found on the PATH, so only a path works. Selecting a genuinely
different qmake SHALL still rerun the build script.

#### Scenario: alternating gates do not rerun the build script [bp_qmake_stable]

- **WHEN** a CMake build tree exists and `verify-fast.sh` runs Cargo directly after `verify-full.sh`
- **THEN** both cargo invocations observe the same `QMAKE` value and the cxx-qt build script does not rerun solely because `QMAKE` changed

#### Scenario: a different qmake still reruns [bp_qmake_change]

- **WHEN** `QMAKE` names a different qmake installation than the previous run
- **THEN** the cxx-qt build script reruns

### Requirement: The cxx-qt build script tracks only the bridge sources

The cxx-qt build script SHALL rerun only when a file it consumes changes: the
checked-in bridge-source list that names the files defining the generated C++
interface, the bridge Rust sources that list names, and the hand-written C++
headers and sources those bridges include. A change to any other file under the
crate — a shell translation unit, a test source, a document, or a Rust source
that carries no bridge module — SHALL NOT rerun the build script and SHALL NOT
cause the generated cxx-qt headers to be rewritten. The hand-written bridge edges SHALL be
tracked explicitly by the build script, because the C compiler helper it uses
emits no change-tracking directive for the sources it compiles.

#### Scenario: a non-bridge Rust source does not rerun the build script [bp_bridge_unlisted_source]

- **WHEN** a Rust source that carries no `#[cxx_qt::bridge]` module, and is not named by the checked-in bridge-source list, changes
- **THEN** the build script does not rerun and the generated headers keep their modification times

#### Scenario: a shell source does not rerun the build script [bp_bridge_tracking]

- **WHEN** a shell C++ translation unit that no bridge includes changes
- **THEN** the build script does not rerun and the generated headers keep their modification times

#### Scenario: a bridge header is tracked [bp_bridge_header_tracking]

- **WHEN** a hand-written C++ header that a bridge includes changes
- **THEN** the build script reruns and the Rust static library is rebuilt with the new header

### Requirement: Generated headers keep their timestamp when their content is unchanged

When the cxx-qt build script regenerates the cxx-qt headers, it SHALL write
each header only when the generated content differs from the content already
on disk. A rerun that produces identical headers SHALL leave their
modification times unchanged, so the C++ build does not treat them as
changed. When the content does differ, the header's modification time SHALL
advance, so the C++ build sees the new interface.

#### Scenario: an identical rerun leaves the timestamps alone [bp_header_stable_mtime]

- **WHEN** the build script reruns and the regenerated headers are byte-identical to the ones on disk
- **THEN** their modification times are unchanged

#### Scenario: a changed header advances its timestamp [bp_header_changed_mtime]

- **WHEN** the build script reruns and a regenerated header differs from the one on disk
- **THEN** that header's modification time advances

### Requirement: A bridge change rebuilds the C++ in the same build

When the `#[cxx_qt::bridge]` module of a bridge Rust source changes, the C++
translation units that include the generated cxx-qt headers — directly or through a
domain membrane header under `cpp/api/` — SHALL be recompiled by the same build that
regenerates those headers, and SHALL compile against the regenerated content. The
build system SHALL detect the bridge change before it decides what to compile, by
refreshing — at configure time — a stamp that records the content of the bridge
modules and that the C++ objects depend on. Because no translation unit outside
`cpp/api/` names a generated header path after the membrane migration, the dependency
SHALL be attached through the membrane headers, or through every translation unit that
includes a membrane or still names a generated header path (`pictura_app/src/`), so
adapter translation units keep the same-build guarantee. The stamp is global: any
bridge edit recompiles every shell and test translation unit; the change keeps that
fan-out global. The stamp SHALL cover, for each bridge file, the bridge module
together with the outer attributes and doc comments directly above it, and the file's
path, and nothing else in that file. An edit outside that text (an implementation
body, a helper, a test) SHALL NOT change the stamp and SHALL NOT recompile the C++.
The stamp SHALL record the whole file instead when it cannot find the bridge attribute
or the module's closing line, or when the text it extracted fails its consistency
check: unequal `{` and `}` counts, an odd number of unescaped `"`, or a `/*`
block-comment opener. A failed check therefore rebuilds too much rather than too
little. Adding or removing a Rust source, or changing the build script that lists the
bridge files, SHALL refresh the stamp. A build that follows a bridge change SHALL NOT
require a second build to pick the new interface up, and a build in which nothing
changed SHALL NOT recompile the C++.

#### Scenario: the bridge change lands in one build [bp_bridge_same_build]

- **WHEN** a bridge module in a bridge Rust source changes and the project is built once
- **THEN** the C++ translation units that include the generated header, directly or through a membrane or adapter header, are recompiled in that build, and the next build recompiles none of them

#### Scenario: an unchanged build recompiles nothing [bp_bridge_no_change]

- **WHEN** nothing under the bridge sources or the shell sources changed and the project is rebuilt
- **THEN** no C++ translation unit is recompiled

#### Scenario: an implementation edit in a bridge file recompiles no C++ [bp_bridge_impl_edit]

- **WHEN** a bridge Rust source changes only outside its `#[cxx_qt::bridge]` module and the attributes above it, and the project is rebuilt
- **THEN** the bridge stamp is unchanged and no C++ translation unit is recompiled

#### Scenario: a module the stamp cannot extract cleanly is hashed whole [bp_bridge_stamp_fallback]

- **WHEN** the stamp finds no closing line for a bridge module, or the extracted text has unbalanced braces, an odd number of unescaped quotes, or a `/*` (for example because a string or block comment inside the module holds a column-0 `}` line)
- **THEN** the stamp records the whole file, so any edit to that file rebuilds the dependent C++

### Requirement: The heaviest C++ translation units are measured and cheapened

The build system SHALL measure the cost of the heaviest C++ translation units
— the shell's menu construction and the Qt Test translation units — and of the
C++ compile pipeline, and SHALL cheapen what dominates by splitting a heavy
source along a concern seam, by reducing debug information, by reducing the
per-suite moc cost, by a precompiled header, or by different development
optimisation flags, whichever the measurement shows pays. A cheapening SHALL be
kept only when, on the same machine, it does not slow a cold C++ build (no
compiler-cache hits) and does not slow a warm rebuild served from the compiler
cache, and it speeds up at least one of them. A cheapening that trades one for
the other SHALL be recorded in the change's design notes with both numbers and
the reason for keeping it. A measured change that pays in neither SHALL be
recorded as skipped rather than shipped, and every record SHALL name the
numbers it was decided on. A kept cheapening that changes compile settings
SHALL apply only to the optimized development configuration (`BUILD_TESTING`
on with Release or RelWithDebInfo); a Debug configure and release packaging
SHALL keep their settings, and the per-source settings that other requirements
pin (such as `-O1` for the heavy command sources and `-g1` for the Qt Test
units) SHALL still take effect. The sources SHALL compile without a
precompiled header, so a configure with precompiled headers disabled builds.

#### Scenario: a heavy source is split or the split is declined [bp_heavy_tu_cheapened]

- **WHEN** the menu-construction source is measured as the heaviest translation unit
- **THEN** it is split along a concern seam as a pure move, or the measurement is recorded as not worth the split

#### Scenario: the test-unit cost is reduced or declined [bp_test_tu_cost]

- **WHEN** the Qt Test translation units are measured as the dominant C++ compile cost
- **THEN** the per-suite moc cost is reduced, or the measurement is recorded as not worth changing

#### Scenario: a compile change is measured both ways [bp_compile_change_measured]

- **WHEN** the design notes are inspected after the change
- **THEN** each compile-pipeline change lists its cold-build and warm-rebuild cost before and after, and its kept or skipped verdict

#### Scenario: packaging and Debug keep their settings [bp_compile_change_release]

- **WHEN** the project is configured with `BUILD_TESTING` off, or as a Debug build
- **THEN** no precompiled header and no development-only optimisation or debug flag appears in the compile commands

#### Scenario: pinned per-source settings still win [bp_compile_change_per_source]

- **WHEN** an optimized development build compiles a heavy command source or a Qt Test unit after a kept flag change
- **THEN** the heavy command source is still compiled at `-O1` and the Qt Test unit at `-g1`

#### Scenario: the sources build without a precompiled header [bp_pch_off_builds]

- **WHEN** the project is configured with precompiled headers disabled and built
- **THEN** every C++ source compiles and the shell and every Qt Test executable link

### Requirement: Development builds compile the Rust library incrementally

An optimized development configure — `BUILD_TESTING` on, a single-config
generator, and `CMAKE_BUILD_TYPE` Release or RelWithDebInfo — SHALL compile the
application's Rust library with a development Cargo profile that enables
incremental compilation. An environment that sets `CARGO_INCREMENTAL=0`, as CI
does, MAY override the incremental setting. That profile SHALL keep the release
profile's runtime semantics: the same overflow-check and debug-assertion
settings, so the development application behaves like the shipped one. A
configure with `BUILD_TESTING` off SHALL compile the Rust library with the
release profile, and a Debug configure SHALL keep the `dev` profile it uses
today. Any other configuration SHALL keep Corrosion's default profile mapping.

#### Scenario: a development configure uses the incremental profile [bp_dev_profile]

- **WHEN** the project is configured locally with `BUILD_TESTING` on, a single-config generator, and the default RelWithDebInfo build type, without `CARGO_INCREMENTAL` set, and the Rust library is built
- **THEN** cargo is invoked with the development profile and incremental compilation is enabled for the workspace crates

#### Scenario: packaging keeps the release profile [bp_release_profile]

- **WHEN** the project is configured with `BUILD_TESTING` off
- **THEN** cargo is invoked with the release profile

#### Scenario: a Debug configure keeps the debuggable profile [bp_debug_profile]

- **WHEN** the project is configured with `BUILD_TESTING` on and the Debug build type
- **THEN** cargo is invoked with the `dev` profile, not the development profile

#### Scenario: the development profile keeps release semantics [bp_dev_profile_semantics]

- **WHEN** the development profile's resolved settings are compared with the release profile's
- **THEN** overflow checks and debug assertions are set the same way in both

### Requirement: Bridge files hold declarations only

Each Rust source that holds a `#[cxx_qt::bridge]` module SHALL hold no
implementation outside that module. Besides the module and the attributes and
doc comments above it, such a file MAY contain only module declarations without
a body (including test modules declared with a `#[cfg(test)]` attribute and
kept in their own files), `use` and `pub use` items, and trait implementations
with an empty body that the bridge requires. It SHALL NOT contain a function
with a body outside the bridge module, nor a module with an inline body. The
bodies of the functions a bridge declares, their helpers and their tests SHALL
live in ordinary modules that the cxx-qt build script does not track, and the
list of bridge files the build script hands to cxx-qt SHALL stay the same.
Moving a body out SHALL be a pure move with no behaviour change. An edit to
such a body SHALL NOT rerun the cxx-qt build script.

#### Scenario: an implementation edit does not rerun the build script [bp_bridge_impl_no_rerun]

- **WHEN** the body of a function that a bridge declares is edited and the project is rebuilt
- **THEN** the cxx-qt build script does not rerun and no generated C++ is recompiled

#### Scenario: bridge files carry no implementation [bp_bridge_decl_only]

- **WHEN** the bridge Rust sources are inspected after the change
- **THEN** none contains a function body or an inline module body outside its bridge module

### Requirement: A clean C++ rebuild regenerates the cxx-qt outputs

After the build tree's outputs are removed with the generator's clean command,
the next build SHALL regenerate every cxx-qt output that the C++ link consumes,
and SHALL succeed without a manual step such as touching the build script or
reconfiguring.

#### Scenario: clean then build succeeds [bp_clean_rebuild]

- **WHEN** a built tree is cleaned with the generator's clean command and built again
- **THEN** the build succeeds and links the shell and every Qt Test executable

### Requirement: CI reuses compiled Rust targets between runs

The CI jobs that compile the Rust workspace for linting and testing SHALL
restore compiled targets from a cache keyed on the toolchain and the lockfile,
so an unchanged dependency graph is not recompiled on every run. Each of those
jobs SHALL use its own cache key. The caches SHALL be saved only by runs on the
default branch, so pull requests restore them without adding entries. Because
only a default-branch run can save the first cache, the jobs' wall time and
cache size after that run SHALL be recorded in a follow-up issue (#1056) rather than
in the change that adds the caching.

#### Scenario: a pull request restores but does not save [bp_ci_target_cache]

- **WHEN** CI runs for a pull request
- **THEN** the lint and test jobs each restore compiled targets under their own key when a default-branch cache exists, and neither job saves a cache

### Requirement: Engine-crate edit cost is measured

The cost of a one-line edit to an engine crate — at least `pictura-core` and
`pictura-render` — SHALL be measured under the development and release Cargo
profiles, broken down by crate, and recorded in the change's design notes. A
per-package profile override SHALL be added only when the measurement shows the
dependents' rebuild dominates, and only when the Qt Test layer's wall time does
not grow by more than the edit time it saves.

#### Scenario: the engine edit cost is recorded [bp_engine_edit_measured]

- **WHEN** the design notes are inspected after the change
- **THEN** they list the per-crate rebuild time for an edit to `pictura-core` and to `pictura-render` under both profiles, and the decision on profile overrides

### Requirement: The renderer's GPU stack is an optional feature

`crates/pictura-render` SHALL carry its wgpu/Vulkan stack behind an optional
`gpu` feature that is off by default. With default features — no `gpu` — the
crate SHALL compile, test, and expose the CPU compositing API without any
`wgpu` or `pollster` dependency in the build. The crate's default feature set
SHALL be empty; `wgpu` and `pollster` SHALL be optional dependencies enabled
only by `gpu`, and the test-only `software-gpu` feature SHALL imply `gpu`.

With the feature disabled, `pictura_render::Backend` and the CPU composite entry
points (`CompositeRequest`, `composite`, `composite_with_blend_time`,
`DocumentComposite`) SHALL remain available with unchanged names and signatures,
and a request made with `gpu_enabled` set SHALL composite on the CPU and report
`Backend::Cpu`.

With the feature enabled, the crate SHALL expose the same GPU surface the
application consumes today: `pub mod gpu`, and the root re-exports of
`probe_backend`, `backend_label`, `set_backend`, `selected_backend`,
`gpu_available`, `device_available`, `gpu_adapter_info`, `gpu_backend_status`,
`compiled_backends`, `env_candidates`, `resolve_candidates`, `platform`,
`dx12_compiler`, `dx12_compiler_label`, `probe_backend_outcome`,
`set_safe_mode`, `Backend`, `GpuAdapterInfo`, `GpuBackend`, `GpuBackendStatus`,
`GpuError`, `Platform`, `ProbeOutcome`, `ProbeReport`, together with
`apply_filter_active` and `filter_gpu_available`. The GPU gate SHALL NOT remove
or rename any of these items.

`pictura-app` SHALL enable the `gpu` feature on its `pictura-render` dependency,
so the application build and its GPU code paths are unchanged, and its
`pictura-render` dev-dependency SHALL keep enabling only the test oracle, which
Cargo unifies with the dependency for test builds. The `gpu` nextest profile and
the `gpu-parity` CI job SHALL continue to be invoked with a feature that enables
`gpu`.

#### Scenario: A default build compiles without wgpu [bp_gpu_default_off]

- **WHEN** `pictura-render` is built or tested with its default features
- **THEN** the manifest declares `wgpu` and `pollster` as optional, lists no
  default features, and the crate compiles and its tests pass without either
  dependency in the graph

#### Scenario: The GPU surface is unchanged when the feature is on [bp_gpu_surface]

- **WHEN** `pictura-render` is built with `--features gpu`
- **THEN** `pictura_render::gpu` and every root re-export listed above resolve,
  and `pictura_render::gpu::Backend` is the same type as
  `pictura_render::Backend`

#### Scenario: A CPU-only build answers a GPU-enabled request on the CPU [bp_gpu_cpu_composite]

- **WHEN** a `CompositeRequest` with `gpu_enabled` set is composited in a build
  without the `gpu` feature
- **THEN** the result is byte-identical to `composite_rgba` and reports
  `Backend::Cpu`

#### Scenario: The application enables the GPU stack [bp_gpu_app_enables]

- **WHEN** the `pictura-app` manifest is inspected
- **THEN** its `pictura-render` dependency enables the `gpu` feature, and its
  dev-dependency enables only `test-oracle` (unified with the dependency for
  test builds)

#### Scenario: The software device spelling implies the feature [bp_gpu_software]

- **WHEN** the manifest's `software-gpu` feature definition is inspected
- **THEN** it contains `gpu`, so the `gpu-parity` job's
  `--features software-gpu` enables the GPU stack

#### Scenario: GPU tests still require a device [bp_gpu_tests]

- **WHEN** the `gpu` nextest profile runs a device-dependent test in a build with
  the feature enabled but no usable adapter
- **THEN** the test fails on its `require_gpu` assertion rather than passing or
  silently skipping

### Requirement: A hand-written bridge edge compiles in exactly one place

Each hand-written C++ source that a Rust bridge declares SHALL be compiled by
exactly one build owner, so one edit neither produces two object files nor
compiles the same source twice. Sources that the cxx-qt build script compiles
SHALL NOT also appear in a `cmake/sources/*.cmake` fragment, and a source in a
fragment SHALL NOT also be passed to the build script's C compiler. The source
list check SHALL treat every build-script-compiled edge as an excluded path
rather than a fragment omission, so an unlisted shell translation unit still
fails.

Tracking the edge in the build script SHALL remain, because the C compiler
helper emits no change-tracking directive for the sources it compiles: a change
to an edge SHALL still rerun the build script. Removing one compile SHALL NOT
remove the rerun trigger. The build script SHALL NOT scan `src/` to discover its
inputs; the checked-in bridge-source list remains the input.

#### Scenario: each edge is compiled once [bp_bridge_edge_single_owner]

- **WHEN** the build is configured and the C++ sources of every target are inspected
- **THEN** no path under `crates/pictura-app/cpp/` appears both in a `cmake/sources/*.cmake` fragment and in the build script's compiled edge list

#### Scenario: an edge edit still reruns the build script [bp_bridge_edge_tracked]

- **WHEN** a hand-written edge source the build script compiles changes
- **THEN** the build script reruns and the Rust static library is rebuilt with the new source, and the source is not additionally compiled by CMake

#### Scenario: an unlisted shell source still fails [bp_bridge_edge_exclusion_exact]

- **WHEN** the source-list check runs after a build-script-compiled edge is removed from a fragment
- **THEN** the check passes for that edge and still fails for any other `.cpp` under `crates/pictura-app/cpp/` that no fragment lists

### Requirement: Keep paint integration tests independent of the app

Both scripted pattern tests SHALL run under pictura-paint in the existing workspace invocation. The app optimization trial SHALL affect only the test profile of pictura_app.

#### Scenario: Scripted pattern cases remain covered [patterns]
- **WHEN** workspace nextest completes
- **THEN** the paint integration suite reports both the bounds and geometry cases without skips or failures

#### Scenario: App test optimization trial [profile]
- **WHEN** the app test optimization is reduced for measurement
- **THEN** the change applies only to the app test build and preserves the engine settings

### Requirement: Report bridge build evidence without rebuilding

The workspace job SHALL report available build script duration and bridge artifact milestones after nextest without another build or new generated-output cache. Unavailable measurements SHALL remain distinct from measured durations and SHALL NOT fail the job.

#### Scenario: Build evidence is available [evidence]
- **WHEN** Cargo timings and relevant bridge artifacts are present
- **THEN** CI records the build script duration and available milestone bounds in the job summary and JSON artifact

#### Scenario: Evidence is incomplete [missing]
- **WHEN** timing inputs or matching outputs are absent, stale or incomplete
- **THEN** unavailable evidence is identified without changing the test result
