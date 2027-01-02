# Developing Kooka Pictura

An onboarding guide to the codebase, its build, its tests, and its workflow.
Before your first change, read [`CONTRIBUTING.md`](CONTRIBUTING.md): the
provenance and licensing rules there are not optional.

## Orientation

Kooka Pictura is two halves stitched together:

- **Engine crates** (`crates/pictura-*`) — the spec math: document model, codecs,
  color, adjustments, filters, selection, ops, paint, rendering, test
  utilities. They are **Qt-free** and testable headless. `pictura-core` has no
  dependencies.
- **The app** (`crates/pictura-app`) — the only Qt crate. A Rust `staticlib`
  exposes a cxx-qt `PictureView` QObject and links into the C++/Qt `pictura`
  binary. All UI lives in its `cpp/` tree.

```
crates/        10 engine crates + the app
  core|codec|color|adjust|filters|ops|paint|select   spec math, no Qt
  pictura-render/   CPU compositing + GPU (wgpu/Vulkan) compute
  pictura-testkit/  golden-image compare / hashing
  pictura-app/      the only Qt crate: Rust cxx-qt bridge + C++/Qt shell
docs/          spec corpus + docs/dev/ working notes
openspec/      change proposals (changes/) + capability specs (specs/)
scripts/       verification gates + Python oracle tools
```

| Crate | Responsibility |
|---|---|
| `pictura-core` | Document/Layer/Channel/Mask/BlendMode/AdjustmentData; no dependencies |
| `pictura-codec` | PSD/PSB read/write: composite and layer channels, masks, adjustment keys, document channels, image resources and metadata |
| `pictura-color` | ICC profiles (sRGB/AdobeRGB/ProPhoto), convert/assign, intents, black-point compensation |
| `pictura-adjust` | Destructive adjustments and the native-depth kernels |
| `pictura-filters` | Blur, sharpen, noise, stylize, pixelate, distort, render, and the artistic families |
| `pictura-select` | Selection coverage, boolean/modify ops, wand, color range |
| `pictura-ops` | Image resize, canvas size, rotate/flip, arbitrary rotation |
| `pictura-render` | CPU compositor, GPU compositor/filter path, document and layer ops |
| `pictura-testkit` | Golden-image compare/hash and the `pictura-diff` CLI |
| `pictura-paint` | Brush/pencil dab-splatting stroke engine |
| `pictura-app` | cxx-qt `PictureView`, Qt C++ shell, panels, tools, bridge |

The documentation corpus has three layers:

- [`docs/`](docs/README.md) — the long-form behavioral contract: what the
  application is supposed to do. **Read-only unless the task allows docs changes**
  (a `docs/` commit needs `TASK-ALLOWS-DOCS`).
- [`openspec/`](openspec/) — capability specs and the design, task list, and
  test plan for each change.
- [`docs/dev/testing-conventions.md`](docs/dev/testing-conventions.md) — how
  every test layer is built and reports; the source of truth for test mechanics.

Start with this guide and the crate that owns the behavior you are changing.
Use [ROADMAP.md](ROADMAP.md) for project status and tracking issues. To resume
a specific change, read its issue and pull request alongside its OpenSpec
proposal, design, and test plan.

## Prerequisites

- Rust 1.98, pinned by `rust-toolchain.toml`.
- Qt 6 with the Core, Gui, Widgets, Svg, and Network modules, plus the matching
  `qmake6` (`qt6-base-dev` on Debian/Ubuntu).
- Qt 6 GUI **private** headers, found as the `Qt6::GuiPrivate` component
  (`interop.cpp` includes `<rhi/qrhi.h>`). On Debian/Ubuntu that is
  `qt6-base-private-dev`; the official Qt binaries (and CI's
  `install-qt-action`) already ship them. Configuration fails naming the missing
  package when they are absent.
- Qt 6 LinguistTools from the same Qt SDK. CMake uses its `lrelease` tool to
  compile and embed the German, Finnish, Arabic, and Hebrew catalogs.
- CMake >= 3.24, Ninja, and the `lld` linker (C++ links use `mold` instead when
  the compiler accepts `-fuse-ld=mold`).
- Little CMS 2 development headers (`liblcms2-dev`). The C++ binary links
  `-llcms2` because a Rust `staticlib` does not propagate its native link
  dependencies.
- Optional, for the oracle tests: ImageMagick 7 (`magick`) and Python
  `psd-tools>=1.19`. Suites self-skip when these are absent.
- Optional, for the `--interop-probe` diagnostic: Vulkan development headers
  (`libvulkan-dev`). The app and its wgpu GPU path build and run without them;
  the probe compiles to a stub when `vulkan.h` is missing.
- **OpenSpec CLI, pinned to 1.13.2** — required, not optional. It is the spec
  workflow for every non-trivial change and runs entirely from the terminal;
  see [OpenSpec — the required spec workflow](#openspec--the-required-spec-workflow).
- Optional, for symbol navigation and LLM-assisted work: the Serena MCP server
  on `PATH`. See [AI-assisted development](#ai-assisted-development).

## Build and run

```bash
bash scripts/with-build-lock.sh -- cmake -S . -B build -G Ninja
bash scripts/with-build-lock.sh -- cmake --build build --parallel
./build/pictura
```

The app is a Rust `staticlib` (`pictura_app`, built by Corrosion from Cargo)
linked into the C++ `pictura` binary. cxx-qt codegen is driven by
`crates/pictura-app/build.rs` and `src/cxxqt_object.rs`. The engine crates stay
Qt-free; only `pictura-app` touches Qt.

Development builds (`BUILD_TESTING` on, the default) compile `pictura_shell` as
a shared library, so the Qt Test suites link one small library instead of two
static archives. Release and packaging builds pass `-DBUILD_TESTING=OFF`, keep
the static shell, and are the only installable form; `cmake --install` on a
development build is not supported.

The `cmake/sources/*.cmake` fragments list every shell `.cpp` explicitly (the
matching `.h` may be listed too for IDE grouping), so a new shell source must be
added to the matching fragment. Qt Test sources go to
`crates/pictura-app/cpp/tests/CMakeLists.txt`. Each QObject header's matching
`.cpp` ends with
`#include "moc_<name>.cpp"` so a header edit recompiles that translation unit
instead of a central moc unit. The CMake configure also links
`compile_commands.json` into the repo root for clangd/Serena C++ navigation; if
C++ cross-file references look fuzzy, reconfigure.

### Localizing the interface

German, Finnish, Arabic, and Hebrew each have a Qt Linguist source file in
`translations/`. German and Finnish use left-to-right layout; Arabic and Hebrew
use right-to-left layout. To refresh their message lists, run the extraction
script with the `lupdate` from your Qt SDK. It scans the Qt shell and includes
labels from the Rust command and tool tables.

```bash
python3 scripts/update-translations.py --lupdate /path/to/qt/bin/lupdate
```

Add `--check` to check coverage, placeholders, and file patterns without
updating any catalog.

For a community translation, open a copy of a catalog in Qt Linguist and set
its target language. Keep the Pictura contexts, English source strings, and
placeholders, and mark translated messages as finished. Save as a `.ts` file.
In Pictura, use **Preferences → Interface → Language → Import Translation**,
select the imported language, and click **Restart Pictura**. The importer
handles finished, context-based singular messages from the bundled message
list. Use plain translations in panel, tool-option, and dialog contexts. Other entries
use the English source text. Built-in catalogs are compiled at build time,
and importing a community file requires no additional tools.

### What the build reacts to

The cxx-qt build script (`crates/pictura-app/build.rs`) watches only what it
consumes: the bridge Rust sources that define the generated C++ interface and
the three hand-written bridge edges under `cpp/`. A shell translation unit, a
test source or a document does not rerun it, and the generated headers keep
their timestamps when their content is unchanged.

A change to a bridge source is picked up in **one** build. At configure time
CMake hashes the bridge sources into `build/pictura_bridge.stamp` and makes the
translation units that include a generated header depend on it, so the C++ is
recompiled against the regenerated header in the same build that regenerates
it. The stamp is rewritten only when the bridge content changes, so a
re-configure does not dirty the whole C++ tree.

No script and no build system exports a `QMAKE` of its own, so the value the
cxx-qt build script's fingerprint compares does not depend on which tool
started the build. A bare `cargo build` has no `QMAKE` and the build script
finds qmake on the PATH; the CMake build's cargo invocation gets the path the
cxx-qt module chose (`Qt::qmake`). The value has to be a path:
`qt-build-utils` runs qmake with a cleared environment, where a bare name is
not found on the PATH. An explicit `QMAKE` in the environment is honoured and
reruns the build script, as it should:

```bash
QMAKE=/path/to/qmake bash scripts/with-build-lock.sh -- cargo build -p pictura_app
```

### Updating desktop artwork

See the [icon and cursor artwork guide](assets/icon-library/README.md) for the
installed paths, JSON bindings, and offline previews. Replace loose SVGs or
adjust bindings between launches. To inspect cache usage, launch with
`QT_LOGGING_RULES=pictura.artwork.cache.debug=true`. The app reports an
artwork cache hit or render for each requested disk-cache variant.

## Architecture and data flow

The engine is the source of truth for pixels and document structure; the app is
a thin Qt shell around it.

- **Bridge.** `crates/pictura-app/build.rs` plus `src/cxxqt_object.rs` drive
  cxx-qt codegen. The Rust-2018 root keeps the `#[cxx_qt::bridge]` and shared
  helpers; concern submodules live under `src/cxxqt_object/`
  (`impl_{core,layers,selection,transform,paint,history,filters}.rs`, and so
  on). Keep the root-plus-directory layout — the generated header path and the
  C++ includes depend on it. A bridge file holds declarations only: the bodies
  of the functions it declares, their helpers and tests live in its child
  module `<name>/imp.rs`, so editing them does not rerun the cxx-qt build
  script (guarded by `build_config::bridge_files_hold_declarations_only`).
- **Boundary.** Qt decodes images to packed RGBA8888 at the app edge
  (`cpp/decode_image.cpp`); the engine never sees a Qt type.
- **Shell.** `cpp/main.cpp` is startup only: it selects the offscreen QPA plugin
  before `QApplication` for `--headless` (which implies `--self-test` when no
  document is given), then calls `runSelfTest`. Large classes are split across
  several translation units registered in `cmake/sources/*.cmake` (for example
  `frame.cpp` → `frame_{columns,session,menus,build,test}.cpp`).
- **Rendering.** The CPU compositor is the reference; the wgpu/Vulkan path is an
  accelerator, never an oracle. GPU interop notes live in
  `crates/pictura-app/GPU-INTEROP-NOTES.md`.

A typical edit therefore touches: engine crate (math + unit test), the cxx-qt
bridge (expose it), the C++/Qt shell (UI), and the matching
`cmake/sources/*.cmake` fragment for any new shell source. Qt Test sources go to
`crates/pictura-app/cpp/tests/CMakeLists.txt`.

## OpenSpec — the required spec workflow

OpenSpec turns work into reviewable change proposals before code is written,
and it is **mandatory for any non-trivial change**. The canonical capability
specs are the contract; a change is a proposal plus validated requirement deltas
plus a task list. You can drive the whole thing from the terminal — no AI agent
is needed. The `/opsx-*` commands and skills under `.opencode/` are conveniences
that wrap the same CLI.

Install the pinned CLI:

```bash
npm i -g @fission-ai/openspec@1.13.2   # >=1.7.0 required for nested specs
```

The day-to-day loop:

```bash
openspec list                                   # active changes
openspec view                                   # one-screen dashboard
openspec show <name> --diff                     # a change and its requirement diffs

openspec new change <kebab-name> --description "..."
# write proposal.md, design.md, specs/<domain>/<capability>/spec.md, tasks.md

openspec status --change <name>                 # which artifact is next
openspec instructions specs --change <name>     # how to write the next artifact
openspec validate <name> --strict
openspec validate --all --strict                # the gate verify-fast.sh runs
openspec archive <name> --yes                   # merge deltas into openspec/specs/
```

Layout and format:

- Changes stay flat under `openspec/changes/<name>/`; only the delta path inside
  a change nests, mirroring the main spec it targets.
- Capabilities live in the two-level tree
  `openspec/specs/{domain}/{capability}/spec.md`. A capability's id is its path
  relative to `specs/` (for example `compositing/layer-compositing`).
- The domains and the mirrored delta-path rule are declared in
  `openspec/config.yaml`.
- Spec format is strict: `### Requirement:` then `#### Scenario:` (exactly four
  `#`), SHALL/MUST wording, at least one scenario per requirement.
- Prefer a new capability name over `MODIFIED` unless the requirement itself
  changes.
- The original milestone briefs are filed with their [OpenSpec archives](openspec/changes/archive/).
  Current requirements are in [the capability specs](openspec/specs/).

The change list is **zero-open**: a change is authored, implemented, and archived
in the pull request that ships it, so `openspec/changes/` holds only `archive/`
on `master`. `scripts/check-openspec-archived.sh` fails a pull request that leaves
a non-archived change; it runs in the guards workflow (including on the release
pull request when `RELEASE_PLEASE_TOKEN` is set) and in `scripts/verify-fast.sh`.

After a CLI upgrade, run `openspec update` to regenerate
`.opencode/skills/openspec-*` and `.opencode/commands/opsx-*`, then commit the
diff. The workflow commands are `/opsx-explore`, `/opsx-propose`, `/opsx-apply`,
`/opsx-archive`, and `/opsx-sync`.

## Test and verify

Rust tests are std `#[test]` only (no framework); nextest runs them.

```bash
cargo fmt --all                                  # CI runs --check
bash scripts/with-build-lock.sh -- cargo clippy --workspace --all-targets -- -D warnings
bash scripts/with-build-lock.sh -- cargo nextest run --workspace   # one crate/test: -p <crate> [name]

bash scripts/verify-fast.sh                      # fmt, clippy, test-report, guards, openspec
bash scripts/verify-full.sh                      # verify-fast with the Qt build, then live checks
openspec validate --all --strict
bash scripts/check-openspec-archived.sh          # zero-open change gate
```

Rust CI runs two independent jobs. `test-workspace` runs the full workspace,
while `test-renderer` runs `-p pictura-render` alone so Cargo feature
unification cannot hide a dependency on `test-oracle`. The required `test`
check waits for both. Each job installs the external comparison tools and
uses a separate compiled-target cache. Download `nextest-junit` for the
workspace or `renderer-junit` for the standalone suite. Each artifact includes
JUnit, the oracle skip log and Cargo's per-crate HTML timing report from the
same nextest invocation. A warm cache can leave few crates to compile.

Oracle suites self-skip when `magick` / `psd-tools` are absent. Profiling and
GPU tests are `#[ignore]`d with a reason string and run with
`--ignored --nocapture`. A test that needs a Vulkan device is
`#[ignore = "requires a Vulkan device; run with --profile gpu --run-ignored all"]` and fails when it is run without one,
so the report counts it as skipped, never as passed. The `gpu` nextest profile
selects those tests and the device-free GPU checks. CI's `gpu-parity` job runs
them on Mesa's lavapipe; the Windows `windows-render` job runs a DX12 device
smoke check on WARP.
The test-only `software-gpu` feature lets the probe accept a software device on
either backend, which release builds reject:

```bash
# any Vulkan GPU:
bash scripts/with-build-lock.sh -- cargo nextest run -p pictura-render --profile gpu --run-ignored all
# no GPU (install mesa-vulkan-drivers):
bash scripts/with-build-lock.sh -- cargo nextest run -p pictura-render --features software-gpu --profile gpu --run-ignored all
```

See
[`docs/dev/testing-conventions.md`](docs/dev/testing-conventions.md) for how
each layer is built and reports.

`scripts/test-report.sh` is the one Qt execution path: CI and the local gates
both call it, and it owns the optional configure, the staged `pictura`-first
build, one smoke run with `two_layers.psd`, the Qt Test build tail, CTest,
and the report. CTest waits for the smoke process and the Qt Test build.
Setting `PICTURA_QT_SELFTEST_OVERLAP=1` lets the smoke run overlap the
build tail. It stays off
until #1570 measures it on four vCPUs. A suite that CTest registered but that
produced no report is a failure, named in the report — a suite that never
started is not a silently missing line.

Linux CI runs that executor in stages. `qt-build` compiles once, runs the
application smoke test and packages the test runtime. Four `qt-ctest` jobs
each run a disjoint group of CTest entries. The assignment uses durations
from `scripts/ci_qt_costs.json` and reserves all four slots for a serial
entry. The required `qt-headless` job checks producer status and merges the
reports against the original registration. Rerunning failed jobs reuses the
latest available result for each group from the same build attempt. Rerun
the entire workflow if the runtime artifact has expired.

The timing artifact contains the merged reports and shard timestamps.
`time_to_last_shard_seconds` measures wall time from the first build job step
through the final CTest finish, including runner setup and runtime transfer.
On master only, a separate one-day artifact carries the full tree so the
aggregate job can save it after all tests pass.

`scripts/check-build-tree.sh` compares the build tree with the sources under
it: the full gate fails when the application binary predates a tracked source
or when a registered suite has no executable, and the fast gate reports the
same staleness. Run `cmake --build build` before the fast gate when it warns.

The slow Qt Test suites are registered in several entries each
(`crates/pictura-app/cpp/tests/CMakeLists.txt`): an entry runs a share of the
suite's test functions, chosen by the `PICTURA_TEST_SHARD` environment
variable, so the layer's wall time is set by the parallel level rather than by
one suite. A suite may share one window across its test functions and stay
sharded when its per-function reset (`init()` and `cleanup()`) makes every
function independent; a suite whose functions build on each other's state
keeps one entry.
`CTEST_PARALLEL_LEVEL` overrides the level, which `scripts/test-report.sh`
takes from the local CPU budget (`PICTURA_JOBS`, 80% of the allowed CPUs by
default) and CI sets to every CPU; plain `ctest` runs serially unless given
`-j`.

### Reading the app test build timings

The workspace job adds `target/ci-bridge-timings.json` to `nextest-junit`
and summarizes the evidence after nextest. Compare Cargo's
`pictura_app build-script (run)` duration with its Rust library test target.
Generated-file timestamps bound the work that produced those files. Parallel
compilation and restored outputs make them unsuitable for attributing exact
CPU time to individual phases. Missing evidence is reported as unavailable.

The scripted pattern integration tests use only paint APIs. Keeping them in
`crates/pictura-paint/tests/` avoids building the normal app library just
to link those tests. Check for both cases in the
`pictura-paint::scripted_pattern` JUnit suite when comparing runs. For the
separate #2080 trial, compare app test optimization levels 1 and 2 on
similarly warm runners. Retain the lower level only if the total workspace
time improves with full coverage, including execution time. Leave the
development and release profiles unchanged.

The workspace job relies on Cargo and the existing compiler cache for the
bridge build. A fresh checkout can trigger generation for all 75 bridge
sources even with C++ cache hits. Replaying only the generated C++ archive
would miss the initializer archive, headers and Cargo link directives,
including paths tied to `OUT_DIR`. Before introducing another cache, prove
that its identity covers the bridge source list and contents, handwritten
edges and included headers, generator and Qt tools, compiler, flags,
features, profile, target and export paths. Require complete outputs, test
invalidation after an input change and recovery from missing files, and
measure restore cost against a fresh build. Keep regeneration enabled until
these checks demonstrate safe reuse and an elapsed-time benefit.

## Headless

```bash
./build/pictura --headless --self-test [file.psd]
```

`--headless` selects the offscreen QPA plugin before `QApplication` starts and
implies `--self-test` when no document is given, so it never blocks. The first
check asserts the platform is `offscreen`.

`--headless --droplet <file.opd> <paths…>` runs a droplet instead and exits: 0
done, 1 an input failed, 2 the droplet could not start. Without `--headless` it
shows a progress window. Either way the profile is read-only.

The C++ self-test in `crates/pictura-app/cpp/selftest.cpp` checks the platform,
image, GPU result and white scratch document. The two-layer fixture adds two
composition checks. The ordered editor workflow runs separately as named rows
in `tst_editor_workflow`. Keep that suite unsharded because later checks use
state from earlier ones.

The smoke process emits one
`pictura self-test: PASS|SKIP|FAIL <suite> <name>` token to stderr per check,
closes with `SUMMARY passed=<n> failed=<n> skipped=<n>`, and uses the exit code
as the failure identity: `ST_FAIL(code)` returns its code, and codes are
append-only. Names carry no milestone. The self-test only shrinks — new GUI
checks are Qt Test cases under `crates/pictura-app/cpp/tests/`, not new
`runSelfTest()` checks.

`--interop-probe` requires a real platform Vulkan instance and is not
offscreen-compatible. `--gpu-probe dx12|vulkan` is the hidden child mode the
Windows launcher uses to test one backend without risking the parent; it is not
for interactive use.

## Profiling

`scripts/profile-tools.py` launches the built app in control mode and times
tool gestures and layer creation end to end (`--scenarios new-layer,new-group`
for the latter). `--save` and `--compare` give a before/after table.

```bash
python3 scripts/profile-tools.py --size 6000x4000 --scenarios new-layer,new-group --metrics
```

`--metrics` starts the app with `PICTURA_METRICS=1`. With that set, the app:

- prints one `pictura metrics: edit label=… composited=… wall_ms=…` line per
  committed edit, plus a `pictura metrics: phase …` line for each Qt-side
  phase such as `layers_panel_refresh`;
- answers the control server's `metrics` method with phase totals, GPU counters
  (resident hits and misses, declines by reason), recent edit records, and up
  to 1,024 canvas frame records. `reset: true` returns the snapshot before
  clearing the phase, edit, and frame history;
- requests device timestamps from the GPU when the device supports them, so
  GPU composites also report `gpu_ms`.

Without the variable it prints nothing and keeps no edit records or phase
totals, and output is unchanged. (The render crate's GPU counters always count:
one atomic add per composite or upload. They are only reported.)
`PICTURA_PAINT_TIMING=1` still prints the per-stroke `[paint-timing]` report.

### Canvas frame captures

On the ARCH-013 reference machine, start the GUI with metrics enabled and a
private control socket. Open a 6000 × 4000 8-bit RGB document and set up the
full-HD viewport for the measurement. Leave the document open while collecting
the snapshot.

```bash
frame_dir=$(mktemp -d)
PICTURA_METRICS=1 ./build/pictura --control --control-socket "$frame_dir/control.sock" \
  --state-home "$frame_dir/state" &
```

Run the following from the repository root once the document is ready. Pan
continuously across the document during the five-second capture. Repeat with
continuous zoom and with the Rotate View tool. Set up the starting viewport for
each gesture before resetting the capture.

```bash
python3 - "$frame_dir/control.sock" <<'PY'
import math
import runpy
import sys
import time

client = runpy.run_path('scripts/profile-tools.py')['Client'](sys.argv[1], 5)
input('Press Enter when ready for the five-second gesture. ')
client.call('metrics', reset=True)
print('Start the gesture', flush=True)
time.sleep(5)
snapshot, _ = client.call('metrics')
if snapshot['frame_records_evicted']:
    raise SystemExit('Capture overflowed. Close other canvases and repeat.')
frames = snapshot['frames']
canvases = {frame['canvas_id'] for frame in frames if frame['input_count']}
if len(canvases) != 1:
    raise SystemExit('Use one document canvas for the gesture.')
canvas_id = canvases.pop()
intervals = sorted(frame['interval_ms'] for frame in frames
                   if frame['canvas_id'] == canvas_id and 'interval_ms' in frame)
if not intervals:
    raise SystemExit('Capture contains no paint intervals.')
print(f'{len(intervals)} paint intervals, p95 = {intervals[math.ceil(.95 * len(intervals)) - 1]:.3f} ms')
for frame in frames:
    if frame['canvas_id'] == canvas_id and frame['cpu_budget_slack_ms'] < 0:
        print('over CPU budget', frame)
PY
```

`interval_ms` measures successive completions on one canvas and includes gaps
between paints. The first paint in a capture supplies the baseline. The phase
fields show active input, tile gather, and Qt draw time. Negative
`cpu_budget_slack_ms` means input and paint together exceeded 16.6 ms.
`gpu_composite_ms`, when available, sums the attributable intervals from the
beginning of the first blend pass through the end of the last. Each excludes
planar conversion and the readback copy. `gpu_present_ms` is `null` because the
measurement ends at Qt canvas paint completion.

### Sampling profiles

`perf` and `samply` attach to the single `pictura` process. A release build
carries no line tables for the application's own code unless the build asks for
them (only the precompiled standard library brings its own), so build a
profiling tree with line tables on both sides:

```bash
bash scripts/with-build-lock.sh -- cmake -S . -B build-prof -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=OFF
CARGO_PROFILE_RELEASE_DEBUG=line-tables-only \
  bash scripts/with-build-lock.sh -- cmake --build build-prof --parallel
```

`CARGO_PROFILE_RELEASE_DEBUG` is Cargo's release-profile override: it applies to
that build only, so `Cargo.toml` and every shipped artifact are unchanged. Set it
on the build command — Corrosion reads the environment when it runs cargo. A
rebuild without it drops the line tables and recompiles the Rust library in full.
Use `=2` instead of `line-tables-only` when inlined frames matter: line tables
give a file and line, while `.debug_info` also lets a report fold an inlined call
into its caller. Configuring this second tree repoints the repository-root
`compile_commands.json` symlink at `build-prof`; reconfigure `build`
afterwards if clangd or Serena should keep using the development tree.

Record with every CPU, on an idle machine, and never under the budget wrapper.
The helper restricts the process to an affinity slice, parallel crates size
their pool from that mask, and thread placement and cache topology follow, so a
budgeted recording describes a smaller machine than the one you ship to.

```bash
perf record --call-graph dwarf ./build-prof/pictura
perf report
samply record ./build-prof/pictura
```

`perf` (`linux-perf` on Debian/Ubuntu) and `samply` (`cargo install samply` or a
release download) must be on `PATH`. Sampling also needs `perf_event_open`:
user-space self-profiling of one process works up to
`kernel.perf_event_paranoid=2`, and kernel frames need `<=1` or `CAP_PERFMON`.
Kernel symbols additionally need the matching debuginfo package. Rust emits no
frame pointers, so ask for `--call-graph dwarf`; the default `fp` unwinds
nothing useful.

`RelWithDebInfo` compiles C++ at `-O2 -g -DNDEBUG` while packaging uses `-O3`,
one optimization level apart. Pass
`-DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O3 -DNDEBUG -g"` at configure time when the
profile must match the shipped codegen exactly; `-g` alone changes no
optimization.

## Common tasks

- **Change behavior.** Write an OpenSpec change first
  ([above](#openspec--the-required-spec-workflow)); implement against its tasks,
  then archive it.
- **Add an engine filter or adjustment.** Add to the owning crate
  (`pictura-filters`, `pictura-adjust`, …) with an inline `#[cfg(test)]` unit
  test, then expose it through the cxx-qt bridge and the Qt shell.
- **Add a GUI check.** Add a Qt Test case under `crates/pictura-app/cpp/tests/`
  (registered in `crates/pictura-app/cpp/tests/CMakeLists.txt`). Do not add
  `runSelfTest()` checks.
- **Keep Help > Search complete.** The Shift+Space search bar rebuilds its
  index from the live app each time it opens, so new menu commands, tools
  (the engine tool catalogue, `pictura_script::tool_catalogue`), and panels with a Window > Panels toggle (`panelToggles()`)
  are found automatically. A new Preferences page goes in the list in
  `buildSearchIndex()` (`search_index.cpp`), and a panel or options-bar control
  worth finding goes in `searchControls()` (`search_controls.cpp`). See
  `docs/02-ui-ux/search-bar.md`.
- **Change `docs/`.** A docs change fails `scripts/guard.sh` unless the commit
  carries `TASK-ALLOWS-DOCS` (or you run with `TASK_ALLOWS_DOCS=1`).

## Worktrees

Work on separate issues in parallel with linked worktrees. Enable the committed
hooks once per clone:

```bash
npm ci --ignore-scripts
git config core.hooksPath .githooks
```

This replaces the clone's default `.git/hooks` entirely — any personal hooks
installed there stop running, and checkouts of branches that predate
`.githooks/` run no hooks at all.

The same opt-in enables `.githooks/commit-msg`. Install Node.js 22 or 24 and
npm for these development tools. Run `npm ci --ignore-scripts` at the root of
**each new or existing worktree** before committing and after lockfile changes.
The hook runs the installed CLI offline and blocks commits if it is missing.
Building or running the application does not require these packages.

The root `npm ci` replaces `node_modules`. Keep the optional PSD oracle
outside the checkout so reinstalling the hooks preserves it. If you previously
installed `ag-psd` at the root, install it once under a separate prefix and
set `NODE_PATH` in each shell that runs the oracle tests.

```bash
npm i --no-save --prefix "$HOME/.local/share/pictura/agpsd" ag-psd@34.1.0
export NODE_PATH="$HOME/.local/share/pictura/agpsd/node_modules${NODE_PATH:+:$NODE_PATH}"
```

Use a subject such as `fix(codec): RLE row padding (#12)`. For documentation
changes the marker may follow the number, as in
`docs: record free-transform-quad (#21) TASK-ALLOWS-DOCS`. The hook and PR
commit check share `commitlint.config.mjs`. Git's `fixup! `, `squash! ` and
`amend! ` prefixes are accepted when the target header has a valid type and
issue suffix. Merge messages and release-please's
`chore(master): release X.Y.Z` remain valid. Run
`python3 scripts/check-commit-msg.py --self-check` to exercise the hook in a
temporary repository.

Create a worktree per issue, next to the repo rather than inside it:

```bash
git worktree add -b type/issue-number-kebab-description ../kooka-pictura-worktrees/{issue}-{name}   # branch convention: see AGENTS.md
```

The `.githooks/post-checkout` hook wires each linked worktree as it appears: it
symlinks `reference-fixtures` to this checkout's copy and points `target` at a
shared `../.target`, so worktrees under the same root reuse one cargo artifact
tree instead of copying it. Treat that tree as **one builder at a time**: cargo
serializes concurrent builds on its build-directory lock, and two worktrees
building different branches ping-pong workspace recompiles. Per-worktree on
purpose: `build/`, `compile_commands.json`, the `.serena` index, and cmake
configure — configure a fresh worktree with:

```bash
bash scripts/with-build-lock.sh -- cmake -S . -B build -G Ninja
bash scripts/with-build-lock.sh -- cmake --build build --parallel
```

Heavy local verification can be serialized across worktrees. It is **off by
default**: set `PICTURA_VERIFY_LOCK=1` in your shell or the user-global env file
(see [Speeding up local builds](#speeding-up-local-builds)) to make
`scripts/verify-fast.sh` and `scripts/verify-full.sh` queue behind one another
instead of running their CMake, cargo, Qt link, and test steps at the same time.
`PICTURA_VERIFY_LOCK_TIMEOUT` bounds the wait in seconds (default 3600; `0`
waits without a limit). A docs-only `verify-fast.sh` run never takes the lock.
The lock lives under the owned `/run/user/<uid>` directory when available,
with `/tmp` as the portable fallback. Private `XDG_RUNTIME_DIR` and `TMPDIR`
values do not change the lock path. Run with the lock from a shell that can
write to that directory and see the other owners' PIDs. In a Codex sandbox
with private PIDs, use the host execution path for serialized builds. The
lock self-check uses an explicit
`PICTURA_VERIFY_LOCK_ROOT` to isolate its fixtures.

Direct heavy commands can take the same lock without going through a gate:

```bash
PICTURA_VERIFY_LOCK=1 scripts/with-build-lock.sh -- cmake --build build --parallel
PICTURA_VERIFY_LOCK=1 scripts/with-build-lock.sh -- cargo nextest run --workspace
```

The wrapper applies the same CPU budget before the opt-in lock
(`scripts/with-build-lock.sh`): it re-execs once through
`scripts/cpu-budget.py`, so the command runs in the shared slice with the
budget's job counts. The wrapper keeps the caller's working directory and
propagates the command's exit code. The committed agent guard is one policy,
`scripts/heavy_command_policy.py`, shared by the opencode plugin,
`.claude/settings.json`, and `.codex/hooks.json`; each refuses a bare `cargo`,
`cmake`, `ctest`, or `ninja` segment and names the wrapped form. The policy
takes `--command` or the hook JSON on stdin, and
`python3 scripts/heavy_command_policy.py --self-check` proves it.

Trust and worktrees:

- Claude Code asks for the workspace trust dialog before project hooks run, and
  `claude -p`/SDK sessions treat the folder as trusted. Its hook runs the policy
  from `${CLAUDE_PROJECT_DIR}`; a worktree on a branch without the commit has no
  hook until it is rebased.
- Codex requires `/hooks` review and trust for the project layer; trust is tied
  to the hook hash, so a policy edit needs re-approval. In a linked worktree
  Codex reads `.codex/hooks.json` from the main checkout and the hook runs the
  policy from there.
- The refusal resolves `scripts/with-build-lock.sh` from the policy's own
  checkout, so a Codex session that reads main's policy in a stale worktree is
  pointed at main's budgeted wrapper, which still runs the command in the
  worktree.
- OpenCode delegates to the same policy. Enrolled OpenCode uses the absolute
  policy path exported by its launcher. Install the global plugin below so
  the adapter also runs when the working checkout predates the guard.

`python3 scripts/check-agent-command-guard.py` verifies the three adapters and
their paths; `scripts/verify-fast.sh` runs it.

A new worktree benefits from `sccache` (see
[Speeding up local builds](#speeding-up-local-builds)) and needs a one-time
`serena project index` if you use Serena there. Remove a finished worktree with:

```bash
git worktree remove ../kooka-pictura-worktrees/{issue}-{name}
```

The shared `../.target` survives removal; reclaim it like any `target/` with
`cargo clean` or `cargo sweep`.

### Managed resource limits for coding agents

On Linux with systemd 254 or later and cgroup v2 CPU and memory delegation,
one `pictura-agents.slice` limits aggregate CPU, memory, and swap use for all
enrolled executors. The generator defaults to 80% of online logical CPUs,
a memory pressure threshold of 38% of physical RAM, a hard memory limit of
50%, and 2 GiB of swap. The launcher checks the actual cgroup limits before
starting an executor. Install or replace an older CPU-only slice from your
main checkout as the regular login user.

```bash
pictura_agent_root="$PWD"
pictura_budget_tool="$pictura_agent_root/scripts/agent_cpu_budget.py"
pictura_agent_build="$pictura_agent_root/scripts/agent-build.py"
pictura_user_units="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
pictura_budget_unit=$(mktemp)
python3 "$pictura_budget_tool" unit > "$pictura_budget_unit" &&
    install -d "$pictura_user_units" &&
    install -m 0644 "$pictura_budget_unit" "$pictura_user_units/pictura-agents.slice" &&
    systemctl --user daemon-reload
rm -f -- "$pictura_budget_unit"
```

On a 64 GiB, 16-thread workstation, another starting point is
`unit --percent 62 --memory-high 24G --memory-max 32G --swap-max 2G`.
That sets the shared CPU ceiling to 9.92 logical CPUs' worth of time. Tune
memory limits using the peak of a single verification run under the slice.

Use the same absolute helper path from every worktree. Configure your
terminal aliases and desktop shortcuts to use it. For OpenCode, install the
adapter in the local server's global plugin directory before starting the
server. Choose an unused name for the symlink.

```bash
pictura_opencode_plugins="${XDG_CONFIG_HOME:-$HOME/.config}/opencode/plugins"
install -d "$pictura_opencode_plugins"
ln -s "$pictura_agent_root/.opencode/plugins/cpu-budget.ts" \
    "$pictura_opencode_plugins/pictura-cpu-budget.ts"
```

```bash
python3 "$pictura_budget_tool" run -- opencode
python3 "$pictura_budget_tool" run -- claude
python3 "$pictura_budget_tool" run -- codex --no-daemon
```

For OpenCode clients that attach to a server, launch the server through
the helper (`run -- opencode serve`) and point each client at that server.
Enroll the actual command executor to protect its shell, builds, and tests.
Restart old executors after replacing the slice configuration.

The standalone Codex form requires a CLI that supports `--no-daemon`.
For a persistent local app server, use a dedicated socket. Run the first
command in a terminal or a user service you own, then run the second in the
worktree you want to use. A managed client must point to that server for its
commands to count toward the quota. The running default server can still
serve other sessions.

```bash
pictura_budget_socket="/run/user/$(id -u)/pictura-agents/codex.sock"
python3 "$pictura_budget_tool" run -- codex app-server --listen "unix://$pictura_budget_socket"
python3 "$pictura_budget_tool" run -- codex --remote "unix://$pictura_budget_socket"
```

Submit heavy commands from managed OpenCode through the absolute runner.
The runner keeps the current working directory and takes one slot shared by
all worktrees. Verification scripts and the existing build wrapper also
join the queue when invoked from an enrolled shell. A timeout reports the
holder and exits. Wait for the holder or cancel it through its runner.
If the runner was killed, use `systemctl --user stop <scope>` on the reported
job. The job's scope, working directory, and slice memory-event snapshots
appear in `journalctl --user -t pictura-agent-build`.

```bash
python3 "$pictura_agent_build" -- bash scripts/verify-full.sh
```

The managed queue derives ownership from the active job's systemd cgroup.
`PICTURA_VERIFY_LOCK=0`, `PICTURA_VERIFY_LOCK_HELD=1`, and an alternate
`PICTURA_VERIFY_LOCK_ROOT` leave managed admission in force. Legacy shells
continue to use the portable build lock and affinity helper.

The launcher sets `SCCACHE_SERVER_UDS` to its own socket and `SCCACHE_DIR` to
`~/.cache/pictura-agents/sccache`. When sccache is installed, the launcher
starts it from the enrolled host scope and verifies its process before
starting the harness. It requires a version with `SCCACHE_SERVER_UDS`
support and keeps the dedicated server available while the slice is active.
Preserve the launcher's cache variables in the harness's shell environment.
If a sandbox denies Unix socket access, sccache can fall back to direct
compilation in the slice. Use `status --pid` to check the worker's placement.

Run this smoke check from the host login session using two enrolled shells in
different worktrees.

1. Run `python3 "$pictura_budget_tool" status` in each actual shell executor.
   Compare the cgroup and finite limits. From the login shell, use
   `status --pid PID` for the compiler cache daemon when present.
2. In the first shell, run
   `python3 "$pictura_agent_build" -- bash -c 'sleep 60 & wait'`.
   In the second, run
   `PICTURA_VERIFY_LOCK=0 PICTURA_VERIFY_LOCK_HELD=1 python3 "$pictura_agent_build" -- pwd`.
   Check that it waits and names the holder. Cancel the first runner with
   Ctrl+C and check that its scope is empty before the second starts.
3. In OpenCode connected to the enrolled server from a stale worktree, ask
   it to execute `cargo --version`. The adapter should refuse it and give the
   absolute runner path. The same command through that runner should succeed.

The managed host controls local executors. Apply separate limits to remote
executors and independently launched services.

To opt out, close the enrolled harnesses and app server, stop the
`pictura-agents.slice` user unit if a background worker is still running, and
remove the slice file you installed. Remove the global plugin symlink if it
was installed for enrollment only. Run `systemctl --user daemon-reload` and
restore your usual launch commands.

## Speeding up local builds

CMake uses normal compiler discovery and keeps the selected compiler in the
build tree. To choose a different compiler, set `CXX` or `CMAKE_CXX_COMPILER`
when configuring a fresh directory. Linux Qt CI uses GCC. See the
[compiler evaluation](docs/dev/clang-gcc-evaluation.md) for measurements.

On ELF platforms, C++ links use
`mold` when the compiler accepts `-fuse-ld=mold`, then `lld`, then the compiler
default; macOS and Windows keep the native linker. A build directory that cached
an explicit `-DCMAKE_EXE_LINKER_FLAGS` needs `-U CMAKE_EXE_LINKER_FLAGS` (or a
fresh directory) to re-probe; `verify-full.sh` does that for you, so force a
choice through the `CMAKE_EXE_LINKER_FLAGS` environment variable instead of a
cached `-D` value. Development builds link `pictura_shell` as a shared library.
An optimized development build (Release or RelWithDebInfo) compiles the Rust
app with the `dev-app` profile: it inherits `release`, so runtime behaviour
matches the shipped app, but compiles incrementally with more codegen units.
A Debug configure uses `dev`; release and packaging keep the static shell and
`--release`. When a build tree's cached linker flags hide an installed mold,
configure warns once with the `-U` command above.

The same optimized development build compiles C++ at `-Og -g1` and, with GCC or
Clang, behind a precompiled header of the Qt and std headers
(`crates/pictura-app/cpp/pictura_pch.h`). It already carries line tables for both
Rust (`dev-app`) and C++ (`-g1`), but it is incremental with many codegen units,
so a sampling profile of the shipped configuration wants the `BUILD_TESTING=OFF`
tree built with `CARGO_PROFILE_RELEASE_DEBUG` — see "Sampling profiles" under
[Profiling](#profiling). The header can hide a missing `#include`; configure a
throwaway tree with `-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON` to check, as CI does.

The local gates run under a CPU budget of 80% of the allowed CPUs: the budget
helper applies an affinity slice shared by concurrent worktrees and exports the
job counts. Override the share with `PICTURA_CPU_BUDGET_PERCENT` (1-100; `100`
uses every CPU). `scripts/test-report.sh` takes its CTest level from that
budget; set `CTEST_PARALLEL_LEVEL` to override it. The
local build-caching check reuses a user-level FetchContent checkout cache under
`${XDG_CACHE_HOME:-$HOME/.cache}/kooka-pictura/fetchcontent`, so repeated
configures do not re-clone cxx-qt-cmake or Corrosion. In its default mode the
check configures the project once; `--full` adds the two other launcher cases
and is what CI runs.

`sccache` is optional. When it is on `PATH`, a plain
`cmake -S . -B build` configures it as the C++ compiler launcher
automatically; an explicit `-DCMAKE_CXX_COMPILER_LAUNCHER=...` still wins. The
launcher applies on a fresh configure, so delete `build/` to pick it up. To route
Rust compilation through it too, export the wrapper before building or testing:

```bash
export RUSTC_WRAPPER=sccache
```

sccache does not cache incrementally compiled crates, so with `dev-app` the
workspace crates in the CMake build pass through it uncached; dependencies are
still cached.

`sccache` persists its cache between sessions: on Linux `~/.cache/sccache`
(macOS `~/Library/Caches/Mozilla.sccache`, Windows
`%LOCALAPPDATA%\Mozilla\sccache`), capped at 10 GiB by default. Override the
location and cap with `SCCACHE_DIR` and `SCCACHE_CACHE_SIZE` (for example
`SCCACHE_CACHE_SIZE=20G`); `sccache --show-stats` reports both plus the hit rate.
If the cache server is unreachable, `SCCACHE_IGNORE_SERVER_IO_ERROR=1` makes the
build fall back to the compiler instead of failing.

Rebuilding the same tree from a different worktree path misses the cache
(keys use absolute paths). To share C++ objects across worktrees, opt in once
per machine by creating the user-global env file from the committed example:

```bash
mkdir -p ~/.config/kooka-pictura
cp .env.example ~/.config/kooka-pictura/env
# then uncomment KOOKA_SCCACHE_SHARE=1 in that file
```

`.env.example` lists every environment variable the project uses and is a no-op
as shipped. The real file lives outside the repository and is never committed —
repo-local `.env` files are gitignored — so the opt-in cannot be forced on other
contributors.

With `KOOKA_SCCACHE_SHARE=1` set (in that file or the process environment),
`.githooks/post-checkout` writes an sccache config — `$SCCACHE_CONF` if set, else
Linux `${XDG_CONFIG_HOME:-$HOME/.config}/sccache/config` and macOS
`~/Library/Application Support/Mozilla.sccache/config` — that lists every
worktree root as a `basedirs` entry and disables `hash_working_directory`, so an
object built in one worktree is reused in a sibling. The list refreshes when a
worktree is added (a removed worktree leaves a stale entry until then, which is
harmless), and the daemon restarts only when the file changes. The hook touches
only a file whose first line is its repo-specific managed-header comment; your
own sccache config, or another clone's, is left alone and sharing simply does
not engage. Opt out by deleting that file and running `sccache --stop-server`.

Two things are machine-global, not per-repo: the config file (so
`hash_working_directory = false` applies to every project using sccache on this
account) and the daemon restart (adding a worktree can restart the server a
concurrent build is using — export `SCCACHE_IGNORE_SERVER_IO_ERROR=1` so such
builds fall back to the compiler instead of failing). Only identical source and
compiler flags hit — a worktree on a different branch still rebuilds — and Rust
is unaffected because worktrees already share `../.target`.

`target/` grows to tens of GB. Reclaim space with `cargo sweep` (install
`cargo-sweep` if you want it) or a plain `cargo clean`.

`scripts/verify-fast.sh` skips fmt, clippy, and tests when every changed path is
`docs/`, `openspec/`, a `*.md`, or under `.serena/`, running only the guard and
spec validation. Otherwise its independent script checks run concurrently and
their logs are reported together. `scripts/verify-full.sh` proves the sccache
wiring by rebuilding one probe object, not by deleting the build tree.

## CI compiler caches

On `master`, `qt-build` warms the GCC build with precompiled headers
disabled. The job reuses the Cargo registry and restores a compatible
CMake build tree when available.
Pull requests can restore compatible master caches. Only master saves full
build trees and Cargo targets. The Qt cache identity ignores changes confined
to the workspace Cargo test profile because Qt uses `dev-app`. The full
manifest remains an input if another profile inherits from `test` or the
manifest cannot be normalized safely.

For a same-repository feature PR, CI checks the author's repository permission through
the GitHub API. Only `write`, `maintain` or `admin` permits saving individual
Rust and C++ outputs with `sccache`. The public author association can hide
private membership and does not determine access. Forks, bot-authored or
bot-triggered runs, read or triage access, and unavailable permission data
all leave the PR cache read-only.

The Release PR (`release-please--branches--master`) reads compiler caches
without saving objects, even for trusted authors. CI and the AppImage,
Linux package, macOS and Windows dry runs still install Qt but disable the
SDK action's automatic cache on that PR. Bundle actions can restore Rust
registry data and skip saving it on dry runs. Real releases keep their
normal cache access. Flatpak uses its own cache lifecycle.

A cold Windows dry run can pass with cache misses if sccache reports
positive compile requests and successful lookups. Windows pins sccache
0.18.0, which can count a rejected write after each read-only miss. The
guard tolerates those rejections up to the miss count. Actual writes,
lookup errors, timeouts or no activity fail the dry run. Cache outages remain warnings on publication.

Later runs on the same PR can reuse compatible objects from its merge ref
and fall back to master. Compiler and flag changes can cause misses even
when the source is unchanged.

The Qt job captures compiler statistics before CTest. Read Rust and C++
counts separately. A restored build tree may need no compilation at all, so
zero compiler hits alone tell you little about build-tree reuse. Unavailable
statistics mean the measurement was missing.

Repository cache usage indicates possible eviction pressure and cannot identify
why a particular object missed. When GitHub omits the quota, the report uses
10 GiB as a reference. The breakdown labels a partial inventory separately
from repository totals. Cleanup runs only on a schedule at minutes 07 and
37 of each hour UTC. The workflow loads the script from master, rotates
discovery every half hour and deletes at most 150 entries per sweep. It
targets exact `refs/pull/<number>/merge` refs and rechecks that the PR is
closed before each deletion. Large caches can take several sweeps to
clear. At 90% of the reported limit
or reference it prioritizes large closed-PR entries while reserving part of
the budget for the regular rotating sweep. Cleanup leaves shared entries
and open PRs alone.

## AI-assisted development

The repository is set up for LLM coding agents; a human contributor can use the
same tooling. AI use is optional — see the project's
[`A note on AI`](README.md#a-note-on-ai) — and every contribution is
human-reviewed. The spec workflow itself is
[OpenSpec](#openspec--the-required-spec-workflow), which is CLI-first and does
not need an agent.

### Serena

Serena is a symbol-level MCP server. Its project config and memories are
committed (`.serena/project.yml`, `.serena/memories/`); `cache/`,
`project.local.yml`, and `compile_commands.json` are ignored. The MCP server is
declared in `opencode.json`, so it needs the `serena` executable on `PATH`.
After a fresh clone, index the project once:

```bash
serena project index
```

Serena updates the index itself as files change. C++ cross-file navigation reads
`compile_commands.json` from the repo root, which the CMake configure links from
`build/`; reconfigure if it is missing.

### How the pieces divide

- `AGENTS.md` — the agent rules (verification, git, non-goals); `CLAUDE.md` just
  imports it.
- `.opencode/` — the OpenSpec skills and slash commands (wrappers over the CLI).
- `.serena/memories/` — durable project knowledge; update it when architecture
  or conventions change.
- `docs/` — the long-form contract, read-only unless the task allows it.

## Conventions

- **Definition of done.** Non-trivial logic (a branch, loop, parser, or
  money/security path) ships with one runnable check: a unit test, a `demo()`
  self-check, or an integration test. Trivial one-liners need none.
- **File size.** Target under 800 LOC; hard cap 1200 for code and 1400 for
  tests. A file over its cap must be listed in
  `scripts/file-size-allowlist.txt`, a ceiling that only shrinks.
- **No unrequested abstractions, no new dependencies** without a stated reason.
- **Milestones (`mNN`) live only in comments, docs, and specs** — never in
  identifiers, string literals, or test names
  (`scripts/check-milestone-names.py`).
- **Docs are gated.** A change under `docs/` fails `scripts/guard.sh` unless the
  commit message carries `TASK-ALLOWS-DOCS` (or you run with
  `TASK_ALLOWS_DOCS=1`).
- **Spec workflow.** Per-change requirements live in `openspec/changes/<name>/`
  and are validated with `openspec validate --all --strict`; archiving merges
  them into `openspec/specs/`.
- **Never weaken a test to make CI pass.** A changed golden baseline needs an
  explicit note in the task result.

## Releases

Releases are automated by
[release-please](https://github.com/googleapis/release-please). Every push to
`master` runs `.github/workflows/release-please.yml`, which maintains a single
Release PR. Merging that PR writes `CHANGELOG.md`, bumps the version, and tags
the release. The first release is `v0.1.0`; its changelog covers the project
history, since there is no prior release.

Versioning follows Conventional Commits: `fix` bumps the patch, `feat` the
minor, and a breaking change (`!` or a `BREAKING CHANGE:` footer) the major. To
force an exact version, add a `Release-As: X.Y.Z` footer to a commit before the
Release PR is cut. (The `release-as` config key exists but upstream marks it
deprecated; prefer the footer.)

Three version files are updated together in the Release PR: `version.txt` (the
strategy's version file), `Cargo.toml` (`[workspace.package].version`), and
`CMakeLists.txt` (`project(... VERSION ...)`); `.release-please-manifest.json`
tracks the last released version. The Cargo and CMake versions are bumped
through the `x-release-please-version` marker on their version line, so keep
that comment when editing them.

`Cargo.lock` is not updated by the Release PR: the workspace-crate versions in
it lag until the next `cargo` command rewrites them, so a release commit is not
`--locked`-buildable until then (`scripts/third-party-licenses.py` uses
`cargo metadata --locked` and will fail first). Packaging workflows must not
assume `--locked` at the tag.

### Release token

`GITHUB_TOKEN` can open the Release PR only if *Settings → Actions → General →
Workflow permissions → Allow GitHub Actions to create and approve pull requests*
is enabled for the repository and allowed by the organization; both are set
here. It still does not start `ci.yml` or `guards.yml` on the Release PR
(GitHub suppresses runs caused by `GITHUB_TOKEN`), so that PR carries no checks.

That is fine while `master` is unprotected. If required status checks are
enabled, set a `RELEASE_PLEASE_TOKEN` secret — a fine-grained PAT with
`contents`, `pull-requests`, and `issues` write — so the PR is authored by a
real token and CI runs on it. The workflow prefers that secret automatically.
The tag points at the Release PR's merge commit, so packaging workflows key off
the release/tag event, not `master`.

### Cutting a release

1. Land work on `master` with Conventional Commit PR titles; release-please keeps
   the open `chore(master): release X.Y.Z` PR current after every push.
2. Review that PR's `CHANGELOG.md` and version bumps, then squash-merge it.
3. The `release-please` run on that merge tags `vX.Y.Z`, publishes the GitHub
   release, and calls the packaging workflows for the tag (`appimage.yml`,
   `linux-packages.yml`, `snap.yml`, `flatpak.yml`, `windows.yml`, `macos.yml`);
   they attach the AppImage, `.deb`/`.rpm`, `.snap`, `.flatpak`, Windows
   installer/portable archive, and macOS DMG to the release.
4. Once `appimage` and `windows` have uploaded, release-please calls
   `package-manifests.yml`, which attaches
   `KookaPictura-X.Y.Z-package-manifests.tar.gz`, and then
   `publish-manifests.yml`, which publishes them (see below).

### Package-manager manifests

`scripts/package-manifests.py generate --version vX.Y.Z --assets DIR --out DIR`
fills the templates in `packaging/package-managers/` with the version and the
SHA-256 of the setup `.exe`, the portable `.zip`, and both AppImages:

- **winget**: `winget/manifests/k/KookaStudio/KookaPictura/X.Y.Z/`, the
  version, installer (`nullsoft`, machine scope), and `en-US` locale manifests,
  laid out as in `microsoft/winget-pkgs`.
- **scoop**: `scoop/kooka-pictura.json` for the portable archive, with
  `checkver`/`autoupdate` so a bucket can bump it on its own.
- **AUR**: `aur/kooka-pictura-bin/PKGBUILD` and `.SRCINFO`. The package extracts
  the AppImage into the same `/opt/kooka-pictura` layout as the `.deb`/`.rpm`
  and sets the package-method marker to `aur`.

`package-manifests.yml` downloads those four assets from the release, runs the
generator, and uploads the bundle. Regenerate for an existing tag with
`gh workflow run package-manifests.yml -f tag=vX.Y.Z`; it uses the dispatched
branch's generator, not the tag's. There is no Homebrew cask until the DMG is
signed and notarized (#704, #1973).

`publish-manifests.yml` then runs `scripts/publish-manifests.py` once per
channel. A channel whose repository secret is missing is skipped with a notice,
so each one starts publishing when its setup is done:

| Channel | Publishes to | Secret | One-time setup |
|---|---|---|---|
| winget | a pull request to `microsoft/winget-pkgs` | `WINGET_TOKEN` | Fork `winget-pkgs` to `KookaStudio/winget-pkgs`. Create a classic token with the `public_repo` scope from an account that can write to the fork (a fine-grained token cannot open the upstream pull request). That account signs Microsoft's CLA on the first pull request. |
| scoop | `bucket/kooka-pictura.json` in `KookaStudio/scoop-bucket` | `SCOOP_BUCKET_TOKEN` | Create the repository, public. Create a fine-grained token with `contents` write on it alone. |
| AUR | `aur.archlinux.org/kooka-pictura-bin.git` | `AUR_SSH_KEY` | Create an AUR account and add the public half of a dedicated, passphrase-less SSH key. The secret is the private key. The first push creates the package. |

Publish an existing tag with
`gh workflow run publish-manifests.yml -f tag=vX.Y.Z`; its release must carry the bundle. Publishing a version again
changes nothing, and the scoop and AUR channels refuse to replace a newer
version. winget pull requests are reviewed by Microsoft, so that channel lags
the release.

### Linux packages

Both packaging workflows start from the same bundle: the composite action
`.github/actions/linux-bundle` builds on `ubuntu-24.04` (so every package needs
glibc 2.39+), stages `cmake --install` into an AppDir, and deploys Qt 6.11 and
its library dependencies into it with linuxdeploy and its Qt plugin. Qt is
bundled because no distro Qt is new enough everywhere (Ubuntu 24.04 ships 6.4).
The install rules, the desktop file (`packaging/pictura.desktop`), and the icon
all use the binary's name, `pictura`.

- **AppImage** (`appimage.yml`): a two-leg matrix, x86_64 on `ubuntu-24.04`
  and aarch64 on the native `ubuntu-24.04-arm` runner. Each leg packs the
  AppDir, runs `--headless --self-test` against the AppImage inside a clean
  `ubuntu:24.04` container of its own architecture (so the runner's Qt cannot
  hide a missing bundled library), and uploads
  `KookaPictura-X.Y.Z-x86_64.AppImage` / `KookaPictura-X.Y.Z-aarch64.AppImage`.
  `linux-bundle` picks the linuxdeploy builds and their pinned SHA-256s by
  `uname -m`. When you bump a linuxdeploy release, re-pin both architectures.
- **deb / rpm** (`linux-packages.yml`): the same x86_64 / aarch64 matrix as the
  AppImage. `packaging/build-packages.sh` moves the
  AppDir to `/opt/kooka-pictura` (the `$ORIGIN` rpath and `qt.conf` keep working),
  links `/usr/bin/pictura`, and installs the desktop entry and icon under
  `/usr/share`. Dependencies are the host libraries the bundle does not carry:
  `dpkg-shlibdeps` computes the deb's `Depends`, and the rpm's ELF scan runs with
  the bundled sonames excluded from `Requires`/`Provides`. Each package is
  installed into a clean `ubuntu:24.04` / `fedora:latest` container of its leg's
  architecture and self-tested before `KookaPictura_X.Y.Z_{amd64,arm64}.deb` and
  `KookaPictura-X.Y.Z-1.{x86_64,aarch64}.rpm` are uploaded. The script takes the
  package architecture from the host (`dpkg --print-architecture`, `uname -m`),
  so it only packages an AppDir built on the same machine. Both packages install the
  license texts under `/usr/share/doc/kooka-pictura/` and the native AppStream
  metainfo (`packaging/pictura.metainfo.xml`) for `pictura.desktop`.

- **Re-run for an existing tag** (failed upload, packaging fix):
  `gh workflow run appimage.yml -f tag=vX.Y.Z` or
  `gh workflow run linux-packages.yml -f tag=vX.Y.Z`, also available from
  *Actions → Run workflow*; `--clobber` replaces existing assets. Dispatching
  with `--ref <branch>` runs that branch's workflow file but checks out the
  tag, so bundle or packaging edits only fully validate on the Release PR.
- **Dry run** — the release-please Release PR runs both builds (and the
  Windows one below) and keeps their output as workflow artifacts instead of
  uploading it. Feature PRs do not run them: a packaging change is validated
  when the Release PR next syncs after that change merges to `master`.
- **Local bundling against a distro Qt is not representative.** linuxdeploy's
  bundled `strip`/`patchelf` mishandle RELR-packed libraries (Fedora's Qt), and
  the result segfaults on plugin load; CI bundles the official Qt binaries.
  `build-packages.sh` itself runs anywhere with `dpkg-dev` / `rpmbuild`.

### Windows packages

`.github/workflows/windows.yml` builds the Windows x64 release artifacts on a
`windows-2022` runner: a portable archive
(`KookaPictura-X.Y.Z-windows-x64-portable.zip`) and an NSIS installer
(`KookaPictura-X.Y.Z-windows-x64-setup.exe`). Supported operating systems are
64-bit Windows 10 (version 1809 or later) and Windows 11; the executable
manifest generated by Qt declares both.

The shared composite action `.github/actions/windows-bundle` builds with MSVC,
stages `cmake --install` into `stage/`, and runs `windeployqt --release` over
`stage/bin/pictura.exe`, so both artifacts carry the Qt runtime and the MSVC
runtime — the portable archive runs without a preinstalled Qt or Visual C++
redistributable. The workflow packs the archive with `Compress-Archive`, builds
the installer with `makensis` and `packaging/windows/installer.nsi`. It then
smoke-tests the shipped forms, not only the staging folder: it extracts the
portable archive and runs `--headless --self-test`, silent-installs `setup.exe`
into a temporary directory and self-tests there, then uninstalls and asserts the
directory is gone. The installer writes an install marker and refuses a
non-empty, unmarked directory; the uninstaller removes files only when that
marker is present.

- **Re-run for an existing tag**: `gh workflow run windows.yml -f tag=vX.Y.Z`,
  also available from *Actions → Run workflow*; `--clobber` replaces existing
  assets. As for the Linux workflows, `--ref <branch>` runs the branch's
  workflow file against the tag's tree.
- **Dry run** — the release-please Release PR runs the same build and keeps
  both artifacts as workflow artifacts instead of uploading them; feature PRs
  never run it.
- **The Windows build cannot run on Linux.** MSVC and `windeployqt` are
  Windows-only, so this job always runs on a Windows runner.

### macOS packages

`.github/workflows/macos.yml` builds the Apple Silicon DMG on a `macos-15`
runner: `KookaPictura-X.Y.Z-macOS.dmg`. A second matrix leg builds the same
bundle natively on `macos-26-intel` as `KookaPictura-X.Y.Z-macOS-x86_64.dmg`.
Both are attached to the release, and the in-app updater picks the one matching
its architecture. An Intel failure does not block the Apple Silicon upload;
re-run the workflow for the tag to add the missing Intel DMG. The bundle targets
macOS 13 or later
(Qt 6.11's floor) and is **unsigned** — there is no Apple Developer account, so
it is not notarized either. Gatekeeper blocks the first launch; macOS 15 removed
the old right-click → Open shortcut. The user has to open the app once, then go
to **System Settings → Privacy & Security → Open Anyway** (or run
`xattr -d com.apple.quarantine /Applications/Kooka\ Pictura.app`). Signing and
notarization are tracked as follow-up #704.

The shared composite action `.github/actions/macos-bundle` builds the
`MACOSX_BUNDLE` target `pictura.app` (`Info.plist` from
`packaging/macos/Info.plist.in`, icon `assets/icons/app.icns`), then runs
`macdeployqt -always-overwrite` to embed the Qt frameworks and plugins into
`Contents/` (the flag also rewrites the pre-copied offscreen plugin's framework
paths), then ad-hoc signs the bundle. The workflow packs the DMG with the pinned
`create-dmg`; `--skip-jenkins` skips the Finder AppleScript, which needs an
interactive session. It then mounts the DMG, runs `--headless --self-test` from
the bundle on the volume with `DYLD_*` and Qt plugin variables unset, and checks
`qt.conf`, bundle-relative `otool -L` output, and the executable's
architecture slice (`lipo -archs`) and `minos` 13.0. Little CMS is linked
statically on macOS
(`lcms2-sys`'s vendored copy, as on Windows), so the DMG needs no Homebrew
dylibs.

- **Re-run for an existing tag**: `gh workflow run macos.yml -f tag=vX.Y.Z`,
  also available from *Actions → Run workflow*; `--clobber` replaces existing
  assets. As for the other workflows, `--ref <branch>` runs the branch's
  workflow file against the tag's tree.
- **Dry run** — the release-please Release PR runs the same build and keeps the
  DMGs as workflow artifacts instead of uploading them; feature PRs never run it.
- **The macOS build cannot run on Linux.** Apple clang, `macdeployqt`, and
  `create-dmg` are macOS-only, so this job always runs on a macOS runner.

### Snap packages

`.github/workflows/snap.yml` builds a strictly-confined snap for x86_64 from a
release tag and attaches it to the release as
`kooka-pictura_X.Y.Z_amd64.snap`. The snap is **unsigned** — install it with
`snap install --dangerous ./kooka-pictura_X.Y.Z_amd64.snap`. Without the flag
snapd stops with "cannot find signatures". The upload job adds this command to
the release notes, once per release; `README.md`, `public_docs/installing.md`,
and the site's Download panel carry it too.

The snap is built from source inside snapcraft (`snap/snapcraft.yaml`), not from
the AppDir the Linux packages share: the `kde-neon-6` extension supplies Qt from
its content snap and plugs, so bundling the linuxdeploy Qt stack would mix two
copies. The build installs the pinned Rust toolchain (`rust-toolchain.toml`) it
needs, and the application reuses `packaging/pictura.desktop` and
`assets/icons/app.png`.

- **Snap Store is not wired yet.** Publishing to the store (credentials, name
  registration, channels) is a future change; for now the `.snap` is a release
  asset only.
- **Re-run for an existing tag**: `gh workflow run snap.yml -f tag=vX.Y.Z`,
  also available from *Actions → Run workflow*; `--clobber` replaces an existing
  asset. As for the other workflows, `--ref <branch>` runs the branch's workflow
  file against the tag's tree.
- **Dry run** — the release-please Release PR runs the same build and keeps the
  `.snap` as a workflow artifact instead of uploading it; feature PRs never run
  it.

### Flatpak packages

`.github/workflows/flatpak.yml` builds the x86_64 bundle
`KookaPictura-X.Y.Z-x86_64.flatpak` from the manifest
`flatpak/io.github.KookaStudio.KookaPictura.yml`. The application id is
`io.github.KookaStudio.KookaPictura`; the runtime is `org.kde.Platform` /
`org.kde.Sdk` 6.11, and x86_64 is the only architecture.

The build runs on the KDE SDK. Before compiling, `flatpak-builder` fetches the
declared sources: the Rust crates from the committed
`flatpak/cargo-sources.json` and the `cxx-qt-cmake`/`corrosion` archives are
downloaded over the network, and the repository tree is copied locally. CMake
and Cargo then run offline against those vendored trees.
Regenerate the cargo sources with
`flatpak-cargo-generator.py Cargo.lock -o flatpak/cargo-sources.json`
(`flatpak/flatpak-builder-tools`) whenever `Cargo.lock` changes, and commit the
result; `scripts/check-flatpak-cargo-sources.py` fails the lint job when a locked
crate is missing. The Rust toolchain comes from the freedesktop `rust-stable`
SDK extension, not from `rust-toolchain.toml`.

The bundle does **not** embed its runtime: `org.kde.Platform//6.11` comes from
Flathub on the installing machine, so the user needs Flatpak installed and the
Flathub remote configured. A cheap `flatpak-builder-lint` job validates the
manifest and metainfo on pull requests that change them.

- **Re-run for an existing tag**: `gh workflow run flatpak.yml -f tag=vX.Y.Z`,
  also available from *Actions → Run workflow*; `--clobber` replaces the existing
  asset. As for the other workflows, `--ref <branch>` runs the branch's workflow
  file against the tag's tree.
- **Dry run** — the release-please Release PR runs the same build and keeps the
  bundle as a workflow artifact instead of uploading it.
- **Not yet wired**: Flathub submission (#708). The metainfo's `<release>`
  version is updated by release-please; its date and release notes are not.
- **File confinement (#647)**. The bundle workflow runs
  `python3 scripts/check-flatpak-portals.py` against the installed package.
  It checks that app storage works and fresh files under home are unreadable
  through their host paths. A home override will fail this check.

To check the actual choosers, close Pictura and run
`python3 scripts/check-flatpak-portals.py --desktop` in a graphical session
with a file chooser portal and the bundle installed. In the launched window,
use File > Open for the printed PNG and File > Save As with the Photoshop
format for the printed PSD. Finish saving and quit. Use the temporary folder
only for the probe, which deletes it on exit. The probe checks the app's
document exports, PSD dimensions and continued denial of the neighbouring
file. Only this interactive run checks desktop grants. The release container
has no desktop portal backend.

## Where to go next

- [`CONTRIBUTING.md`](CONTRIBUTING.md) — provenance, asset, and dependency rules.
- [`docs/README.md`](docs/README.md) — how to read the spec corpus.
- [`ROADMAP.md`](ROADMAP.md) — what ships, what is planned, what is not.
- [`docs/dev/psd-support-roadmap.md`](docs/dev/psd-support-roadmap.md) — the
  detailed PSD/PSB gap ledger.
