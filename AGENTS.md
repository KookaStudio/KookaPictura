# Agent guide — Kooka Pictura

Documentation-first reimplementation of **Adobe Photoshop CS6** (v13) in
**Rust + Qt6** on Linux. `docs/` is the long-form behavioral contract; code
lives in `crates/`.

## Start here

- `docs/dev/testing-conventions.md` — how every test layer is built and reports.
  The source of truth for test mechanics; don't restate it, follow it.
- `DEVELOPING.md` — onboarding: build, architecture, common tasks, OpenSpec CLI.
- `CONTRIBUTING.md` — provenance, asset, and dependency rules (not optional).
- `docs/dev/doc-code-parity-gaps.md` — docs↔code parity-gap register: what is specified but missing, partial, or divergent, each gap linked to its issue.

## Layout

```
docs/          spec corpus + docs/dev/ working notes (read-only unless tasked)
openspec/      change proposals (changes/) + capability specs (specs/)
crates/        10 engine crates + the app
  core|codec|color|adjust|filters|ops|paint|select   spec math, no Qt
  pictura-render/   CPU compositing + GPU (wgpu/Vulkan) compute
  pictura-testkit/  golden-image compare / hashing
  pictura-app/      the only Qt crate — Rust bridge (src/cxxqt_object/*) + C++/Qt (cpp/)
scripts/       verification gates + Python oracle tools
```

The app is a Rust `staticlib` (`pictura_app`, built by Corrosion from Cargo)
linked into the C++ `pictura` binary. cxx-qt codegen is driven by
`crates/pictura-app/build.rs` + `src/cxxqt_object.rs`. **New shell `.cpp` files
must be added to the matching `cmake/sources/*.cmake` fragment explicitly — there
is no globbing; the matching `.h` may be listed too for IDE grouping. Qt Test
sources go to `crates/pictura-app/cpp/tests/CMakeLists.txt`.**

## Commands

```bash
cargo fmt --all                                  # CI runs --check; no compiler, stays bare
bash scripts/with-build-lock.sh -- cargo clippy --workspace --all-targets -- -D warnings
bash scripts/with-build-lock.sh -- cargo nextest run --workspace   # one crate/test: -p <crate> [name]
bash scripts/with-build-lock.sh -- cargo test -p pictura-render --test document document_oracle::       # one integration suite
bash scripts/with-build-lock.sh -- cargo test -p pictura-core -- <name> --ignored --nocapture # ignored profiling/GPU
bash scripts/test-report.sh                      # shared Qt executor: build, tests, CTest, report
bash scripts/verify-fast.sh                      # fmt, clippy, test-report, file-size, guard, openspec
bash scripts/verify-full.sh                      # verify-fast with the Qt build, then live checks
bash scripts/with-build-lock.sh -- <command>     # applies the CPU budget and the opt-in lock
openspec validate --all --strict                 # openspec 1.13.2
bash scripts/with-build-lock.sh -- bash -c 'cmake -S . -B build -G Ninja && cmake --build build --parallel'
./build/pictura --headless --self-test [file.psd]
```

Local gates run under a CPU budget of 80% of the allowed CPUs; the budget is an
affinity slice shared by concurrent worktrees, and `PICTURA_CPU_BUDGET_PERCENT`
(1-100) overrides the share. The wrapper applies the same budget: wrap a direct
heavy command in `scripts/with-build-lock.sh -- <command>`. The build lock stays
opt-in (`PICTURA_VERIFY_LOCK=1`) and makes the command queue. The committed
agent guard is one policy, `scripts/heavy_command_policy.py`, shared by the
opencode plugin, `.claude/settings.json`, and `.codex/hooks.json`; each refuses
a bare `cargo`, `cmake`, `ctest`, or `ninja` segment before it runs and names
the wrapped form. Claude Code asks for workspace trust; Codex needs `/hooks`
trust, re-approved when the hook hash changes. In a linked worktree, Claude Code
runs the policy from `${CLAUDE_PROJECT_DIR}`, while Codex reads its project hook
manifest and runs the policy from the main checkout; rebase stale worktrees for
Claude. The refusal names the wrapper from the policy's own checkout, so a
stale worktree running main's policy is pointed at main's budgeted wrapper.

Managed Linux agent sessions use the operator-installed `pictura-agents.slice`
with shared CPU, memory, and swap limits. Submit heavy work in managed
OpenCode with `python3 /absolute/main/scripts/agent-build.py -- <command>`.
The queue is shared across worktrees. A queue timeout ends the attempt.
See DEVELOPING.md for enrollment and the harmless smoke check.

Toolchain is pinned by `rust-toolchain.toml` (1.98). Qt is the system Qt 6
(`qmake6 -query QT_VERSION`). Cargo links with `lld` (`.cargo/config.toml`);
CMake links C++ with mold when the compiler accepts it, otherwise lld, otherwise
the compiler default, and builds with Ninja. `deny.toml` gates licenses and
dependencies; CI runs `cargo deny check`.

Development builds (`BUILD_TESTING` on, the default) build `pictura_shell` as a
shared library, and an optimized one compiles the Rust library with the
incremental `dev-app` Cargo profile (it inherits `release`). Doctests are
disabled workspace-wide (`doctest = false`). Release and packaging builds pass
`-DBUILD_TESTING=OFF`, keep the static shell, and are the only installable form.
`scripts/test-report.sh` runs the Qt suites on the local CPU budget (80% of the
allowed CPUs by default) and CI on every runner CPU (plain `ctest` runs serially
without `-j`); override with `CTEST_PARALLEL_LEVEL`. Each QObject header's
matching `.cpp` ends with `#include "moc_<name>.cpp"`, so header edits avoid a
central moc unit.

Local C++ builds use `sccache` automatically when it is installed. Sharing that
cache across git worktrees is opt-in: set `KOOKA_SCCACHE_SHARE=1` in the
user-global env file created from `.env.example` (see `DEVELOPING.md`, "Speeding
up local builds").

## Serena (symbol intelligence)

The repo is already a Serena project: commit `.serena/project.yml` and
`.serena/memories/*`; only `cache/`, `project.local.yml`, and
`compile_commands.json` are gitignored. Prefer its LSP tools (`find_symbol`,
`find_referencing_symbols`, `replace_symbol_body`, `rename_symbol`) over text
search, and read the relevant memory before a non-trivial task.

- **Index upkeep.** `serena project index` is needed only once, after a fresh
  clone; afterwards Serena updates the index itself as files change.
- **C++ needs a compile database.** clangd reads `compile_commands.json` from the
  repo root, linked there by the CMake configure; if C++ navigation looks fuzzy,
  (re)configure first.
- **Keep memories current.** Update `.serena/memories/*` (via `write_memory`) when
  conventions or architecture change.

## Headless mode

`./build/pictura --headless` selects the offscreen QPA plugin before
`QApplication` and implies `--self-test` when no document is given, so it never
blocks. `--interop-probe` requires a real platform Vulkan instance and is **not**
offscreen-compatible. See `DEVELOPING.md` for the self-test token protocol.

## Verification (the non-obvious parts)

- **The C++ self-test covers startup and composition.** The ordered editor
  checks now run as named rows in the unsharded `tst_editor_workflow` suite.
  The six smoke checks in `crates/pictura-app/cpp/selftest.cpp` use
  `selftest_report.*` to emit one token per check to stderr
  (`pictura self-test: PASS|SKIP|FAIL <suite> <name>`), closed by
  `SUMMARY passed=<n> failed=<n> skipped=<n>`. **The exit code is the failure
  identity** — `ST_FAIL(code)` returns its code; codes are append-only, and
  names carry no milestone.
- Add a check with `ST_BEGIN` / `ST_PASS` / `ST_SKIP` / `ST_FAIL` / `ST_FINISH`,
  register the file in `cmake/sources/selftest.cmake`, take the next free code,
  and keep each `selftest*.cpp` inside its `scripts/file-size-allowlist.txt`
  ceiling.
- **Qt Test is the GUI growth path.** The app C++ builds as a `pictura_shell`
  static library (every app source except `main.cpp` + `selftest*`); suites in
  `crates/pictura-app/cpp/tests/tst_*.cpp` link it plus `Qt6::Test`, gated on
  `BUILD_TESTING`, and run offscreen via
  `ctest --test-dir build -R '^tst_' --output-on-failure`.
  `scripts/test-report.sh` runs CTest and folds
  `build/qt-test-results/*.xml` into the unified report. New GUI checks go here
  — the self-test only shrinks (retired exit codes are never reused). The
  mechanical guard is `scripts/check-selftest-budget.sh` with the lower-only
  budget in `scripts/selftest-budget.txt`, run by `verify-fast.sh` and the
  guards CI workflow.
- Rust tests are std `#[test]` only (no framework). Oracle tests self-skip when
  `magick` / `psd-tools` are absent; CI's `test` job installs both. Profiling
  and GPU tests are `#[ignore]`d with a reason string (`--ignored --nocapture`).
- **The report is honest about missing suites.** A CTest-registered suite that
  produced no JUnit report fails the run and is named: a suite that never
  started is not a silently missing line. The report captures one application
  self-test with `two_layers.psd`. CTest waits for that process and the Qt Test
  build. Setting `PICTURA_QT_SELFTEST_OVERLAP=1` lets the smoke process
  overlap the build tail (off by default, awaiting #1570's
  measurement).
- **The gates check the tree they test.** `scripts/check-build-tree.sh` fails
  the full gate when `build/pictura` predates a tracked source under
  `crates/pictura-app` or when a registered suite has no executable, and the
  fast gate reports the same staleness.
- **The slow Qt suites are registered in several entries each.** An entry runs a
  share of the suite's test functions, chosen by `PICTURA_TEST_SHARD`, so the
  layer's wall time is set by the parallel level and not by one suite. A suite
  may share one window across its test functions and stay sharded when its
  per-function reset (`init()` and `cleanup()`) makes every function
  independent; a suite whose functions build on each other's state keeps one
  entry.

## Spec workflow (OpenSpec)

[OpenSpec](https://github.com/Fission-AI/OpenSpec) turns work into reviewable
change proposals before code. `docs/` remains the long-form contract; OpenSpec
carries the per-change *requirements* and task list. **It is mandatory for
non-trivial changes and works from the CLI, with or without an agent** (the
`/opsx-*` commands wrap the same CLI; see `DEVELOPING.md`).

- A change lives flat in `openspec/changes/<kebab-name>/`:
  `proposal.md` (why / what / capabilities), `design.md` (how),
  `specs/<domain>/<capability>/spec.md` (ADDED / MODIFIED / REMOVED deltas),
  `tasks.md` (checklist). Only the delta path inside a change nests.
- Capabilities live in `openspec/specs/<domain>/<capability>/spec.md`; a
  capability's id is its path relative to `specs/` (e.g.
  `compositing/layer-compositing`). Taxonomy and the mirrored delta-path rule
  are in `openspec/config.yaml`. Prefer new capability names over `MODIFIED`
  unless the requirement itself changes.
- Format is strict: `### Requirement:` then `#### Scenario:` (exactly four `#`),
  normative SHALL/MUST wording, at least one scenario per requirement. Validate
  with `openspec validate --all --strict` before committing.
- CLI pinned to 1.13.2 (minimum 1.7.0 for nested specs); CI installs the same
  pin. Run `openspec update` to regenerate `.opencode/skills/openspec-*` and
  `.opencode/commands/opsx-*` after an upgrade, and commit the diff.
- Archive a completed change with `openspec archive <name>` to merge its deltas
  into `openspec/specs/`. Before archiving, review `ROADMAP.md` and `PARITY.md`
  and refresh both trackers in the same PR when feature coverage moved.
  Pre-OpenSpec milestones and their historical briefs live under
  `openspec/changes/archive/`. Current requirements live in `openspec/specs/`.
- **Zero-open.** Author, implement, and archive a change in the pull request that
  ships it, so only `archive/` remains under `openspec/changes/`.
  `scripts/check-openspec-archived.sh` (guards workflow + `verify-fast.sh`) fails
  a pull request that leaves a non-archived change.

## Git conventions

- **Commits** — [Conventional Commits](https://www.conventionalcommits.org/):
  `type(scope): description (#issue)`. Valid types: `feat`, `fix`, `docs`,
  `style`, `refactor`, `perf`, `test`, `build`, `ci`, `chore`, `revert`
  (no `bug` — use `fix`). Scope is optional but preferred (the crate, module,
  or system affected).
- **Every commit ends with its GH issue number in parentheses**, e.g.
  `fix(codec): RLE row padding (#12)`. Open or reuse an issue first. A `docs/`
  change also carries `TASK-ALLOWS-DOCS` (guard rule 4) after the description:
  `docs: record free-transform-quad (#21) TASK-ALLOWS-DOCS`.
- **Claim the issue when you start.** When you open a branch for an issue,
  assign it to yourself and leave a short comment saying work has begun, so
  nobody duplicates the effort.
- **Branch names** — `type/issue-number-kebab-description`, e.g.
  `feat/14-port-release-please`; include the issue number after the slash.
- **GH issue titles** — the conventional prefix, no number, e.g.
  `feat: port the healing family from photorust`.
- **PR titles** — conventional prefix + issue number in parentheses, e.g.
  `feat: port the healing family (#10)`.
- **Tracker review.** Before opening or updating a PR that ships or removes a
  feature, and before archiving its OpenSpec change, review `ROADMAP.md` and
  `PARITY.md`. Include both in the same PR whenever feature coverage changes.
- **Enforcement** — CI checks PR titles and every PR commit (`pr-conventions`
  workflow, Conventional Commits with the type list above); the title check
  fails on a malformed title. Squash-only merging makes the PR title the commit
  release-please reads. It blocks merge only once `Conventional PR title` is a
  required status check on `master`. Commitlint checks the issue suffix locally
  and in PR commits, allowing the trailing `TASK-ALLOWS-DOCS` marker, merges
  and release-please's `chore(master): release X.Y.Z`. For tracked hooks run
  `npm ci --ignore-scripts` in each worktree (see DEVELOPING.md, Worktrees).

## Rules

1. **Specs are the contract.** Do not change `docs/` unless the task says so;
   any `docs/` change needs `TASK-ALLOWS-DOCS` or `scripts/guard.sh` fails.
   Commit docs separately; `GUARD_BASE=<ref>` re-checks committed docs changes.
2. **Definition of done.** Non-trivial logic (a branch, loop, parser, or
   money/security path) ships with one runnable check: a unit test, a `demo()`
   self-check, or an integration test. Trivial one-liners need none.
3. **No unrequested abstractions.** No factory for one product, no trait with one
   implementation, no config for a constant. Delete over add.
4. **No new dependencies** without stating why in the commit/task result. Prefer
   std and already-present crates.
5. **Behavioral parity only where the oracle exists.** Adobe's closed algorithms
   are approximated and marked as such; never claim verified parity without a
   test that proves it.
6. **Determinism.** Golden comparisons run on CPU; GPU is an accelerator, not an
   oracle. Fix seeds for anything random.
7. **No comments explaining what the code says.** Comment only non-obvious
   intent. Mark deliberate shortcuts with a `ponytail:` comment naming the
   ceiling.
8. **Escalate, don't guess.** If a spec is ambiguous or a dependency/toolchain
   decision is needed, stop and report the blocker rather than inventing scope.
9. **File size.** Target under **800 LOC**; hard cap **1200** for code and
   **1400** for tests. Tests are detected by path: Rust under `tests/` or named
   `tests.rs`, C++ `*_test.{cpp,h}`. A file over its cap must be listed in
   `scripts/file-size-allowlist.txt`, a ceiling that only shrinks. Split along
   class/concern seams with pure moves (no behavior change).
10. **Milestones (`mNN`) live only in comments, docs, and specs** — never in
    identifiers, string literals, or test names. `scripts/check-milestone-names.py`
    (run by `guard.sh`) enforces this.
11. **GUI test migration guard.** New GUI checks are Qt Test cases under
    `crates/pictura-app/cpp/tests/`, never new `runSelfTest()` checks; the
    self-test only shrinks and retired exit codes are never reused (see
    Verification).
    New checks observe behavior through dispatch, the bridge, signals or public queries. The header `ForTest` budget only shrinks.
12. **Roadmap and parity.** A pull request that ships or removes a feature
    updates the affected capability rows in `PARITY.md` and `ROADMAP.md` in
    the same change. Tick shipped items and link every remaining `[ ]` item to
    its GitHub issue. Guards generate the headline and category totals from the
    rows. Add a baseline history snapshot for a release or explicit assessment.

## Anti-patterns

- Weakening or deleting a test to make CI pass. Changing a golden baseline
  requires an explicit note in the task result.
- Committing build artifacts (`target/`, `build/`, `.opencode/node_modules/`).
- Touching unrelated files. Keep diffs scoped to the task.

## Workflow (mandatory order)
1. DELEGATE: Use the `gh-reader` subagent for all GitHub reads
   (repo status, PRs, issue body/comments, CI status). Never read these yourself.
   If `gh-reader` fails twice, or hangs for more than about two minutes, stop
   delegating and read GitHub directly with the current model.
2. CLARIFY: Before writing any code, list unclear requirements, risks, or
   missing info from the issue. Ask the user and WAIT for answers.
   If nothing is unclear, say so explicitly and proceed.
3. TEST PLAN: Before implementing, write `test-plan.md` in the change folder:
   one row per spec scenario (its `[tag]`, or its title when untagged) →
   steps, expected result, and a Coverage cell naming the automated tests
   (`tst_<suite>::<case>` for Qt Test, `<crate>::<fn>` for Rust) or
   `manual: <reason it can't be automated>`. The `/test-plan` skill drafts it.
4. IMPLEMENT: Write all code changes, plus a test for every plan row that can be
   automated (Qt Test for GUI, std #[test] for engine). Do NOT run
   build/compile/test-build commands.
5. COMPILE LAST: Only after all code is finished, run the build once.
   Fix errors, then rebuild only if code changed. Do not use more than 80% of available CPUs for compiling.
6. PR: List the plan's manual rows in the PR body as a reviewer checklist.
   `scripts/check-test-plan.py` (verify-fast and the guards workflow) fails a
   touched change with no plan, an unplanned scenario, or a missing test.
