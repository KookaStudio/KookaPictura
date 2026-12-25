# App architecture (pictura-app)

Entry points: `mem:core`, `mem:conventions`, `mem:task_completion`.

`crates/pictura-app` is **the only Qt crate**. Rust is built as a `staticlib` (+ `rlib` for Rust
tests) and linked into the C++ executable `pictura` by CMake via `cxx_qt_import_crate`
(Corrosion). Engine crates stay Qt-free.

## cxx-qt bridge

- Codegen is driven by `crates/pictura-app/build.rs` + `src/cxxqt_object.rs`.
- `cxxqt_object.rs` is a **Rust-2018 root** that keeps the `#[cxx_qt::bridge]`,
  with concern submodules under `src/cxxqt_object/`:
  `impl_{core,layers,selection,transform,paint,history,filters}.rs`, `helpers.rs`,
  `layer_codec.rs`, `geometry.rs`, `image_view.rs`, `hit_testing.rs`, `tests.rs`, `tests_impl.rs`.
  Qt-free planar sampling and conversion live in `crates/pictura-render/src/planar.rs`.
- Keep the root + directory layout: the generated-header path and the 14 C++ includes depend on it.
- **Bridge files hold declarations only.** Every file build.rs hands to cxx-qt (`cxxqt_object.rs`,
  `decode_bridge.rs`, `cxxqt_object/**/<name>.rs` with a `#[cxx_qt::bridge]`) keeps only the bridge
  module, body-less `mod` declarations, `use`/`pub use` items, and empty trait impls;
  the guard `build_config::bridge_files_hold_declarations_only` enforces it. Bodies, helpers, types
  and tests live in the child module `<name>/imp.rs` (out-of-line test files under
  `<name>/imp/`), so editing them does not rerun the cxx-qt build script. `<name>.rs` declares
  `mod imp;` and re-exports with a glob (`use imp::*;`, or a `pub(...)`/`pub` glob matching the
  widest item, e.g. `pub(in crate::cxxqt_object) use imp::*;`), and `imp.rs` starts with
  `use super::*;` to see the bridge module, the kept imports and the sibling child modules. An item that was private in `<name>.rs` is `pub(super)` in
  `imp.rs`; one that was `pub(super)` is `pub(in crate::<parent>)`.
- Qt decodes images at the app boundary to packed RGBA8888 (`cpp/decode_image.cpp`); the engine
  never sees Qt types.

## Operation status (#645)

- `pictura-error` owns the fixed-width operation status registry and guarded Rust result. Qt receives the raw code separately from operation-specific details and outcome.
- Native Open carries status and memory refusal by request token. Native Save carries publication phase independently of its code and checks the originating document generation. Save a Copy reports uncertainty on the destination without attaching a recovery obligation to the source.
- Whole-document work stages mutations and checks a worker's source before publishing. The filter and adjustment worker stages an independent history index over shared tile storage, then installs history and pixels together. Catch unwinds inside staged work while the original live state remains recoverable.

## Reading the picture (#1216, #1274)

- A layered RGB document keeps no stored composite. Readers go through
  `src/cxxqt_object/picture.rs` and never build a whole one: `picture_region` (a rect),
  `stream_picture` (256-row bands, e.g. `picture_rgba` for export), `sample_tiles` +
  `tile_source` (a `pictura_select::ImageSource` for wand/Grow/Similar/Refine Edge; owned
  `PictureTiles` for the Magnetic Lasso), and `preview_picture` / `preview_display` (the
  coarsest pyramid level covering a preview). The whole `picture()` is left for whole outputs.
- New free bridge functions go in a domain bridge file, not `cxxqt_object.rs`: the root has a
  line budget (`build_config::bridge_count_within_budget`).
- Reader heap guards: `tests_profiles/memory/readers.rs` (`output + half a composite` at 4250²).

- `pictura_render::PyramidLevel`, `SMALLEST_SIDE` and `TILE` live in the unconditional
  `pyramid_level` module. `ViewPyramid` and `Planes` are independent whole-rebuild
  test references, compiled only for renderer unit tests or `test-oracle`. The
  app enables that non-default renderer feature only through its dev-dependency.

## Quick Mask selection and presentation

- Runtime mask coverage is `DocumentSession.quick_mask.coverage` (None means implicit full coverage). While active, `DocumentSession.selection` is the independent temporary editing constraint; entry moves the original selection into coverage, exit replaces the constraint with coverage. Never write mask strokes into the selection slot.
- `Snapshot.quick_mask: Option<Option<Selection>>` distinguishes ordinary history entries from Quick Mask entries, including implicit-full coverage. The session attaches it after capture and interprets restores according to the current mode; mode toggles do not create history states.
- Quick Mask strokes participate in `is_painting` and the existing region/deferred-present queue. Dabs emit damage without whole-frame revision or `changed`; mode/display/history changes invalidate the whole presentation. Native RGBA crops sample coverage rows directly.
- Crop-backed canvas modes need damage patches at every pyramid level. Stored-level views do not keep the crop cache; assuming every zoomed-out view has one causes full overlay redraws per dab.

## Document tab host

`DocumentTabs` owns a document-only `QTabBar` in a `QScrollArea` and a `QStackedWidget` page stack. It synchronizes selection and reorders while the registry owns document/window mapping. The active tab keeps its intrinsic width; inactive tabs may elide, and the horizontal scroll bar exposes oversized labels and close controls. Tab text escapes Qt mnemonics; accessible names retain the original text.

## C++/Qt shell (`crates/pictura-app/cpp/`)

- **New shell `.cpp` files MUST be added to the matching `cmake/sources/*.cmake` fragment explicitly — there is no globbing. The matching `.h` may be listed too for IDE grouping; self-test TUs go in `cmake/sources/selftest.cmake` and Qt Test sources in `crates/pictura-app/cpp/tests/CMakeLists.txt`.**
- `main.cpp` is startup only: selects the offscreen QPA plugin before `QApplication` for `--headless`
  (which implies `--self-test` when no document is given), then calls `runSelfTest`.
  `--dump-theme` prints the theme token JSON and exits before any window/session code.
- Large classes are split across several TUs registered in `cmake/sources/*.cmake` (`frame.cpp` →
  `frame_{columns,session,menus,build,test}.cpp`; `panels/panel_column.cpp` →
  `panel_column{,_drag,_iconic,_menu,_test}.cpp` + `panel_float.cpp`; etc.).

## Profile persistence

- Rust `src/prefs.rs` owns typed application preferences in
  `$XDG_CONFIG_HOME/kooka-pictura/prefs.toml`. Qt submits field-level edits through
  `cpp/preferences.cpp`. Window geometry, dock layout, workspaces, and recents
  remain state. Test fixtures must isolate both roots.
- Publish the preferences document before removing legacy keys from session
  JSON. Session migration and a pending version 1 backup both require a valid
  base before committing partial preference edits.
- Profile presence locks cover both config and state roots. Reset registers
  recovery on both roots before publishing, and startup recovers interrupted
  publications before loading preferences. Import receipts and the agent
  recovery guard are local metadata excluded from portable backups.

## Design system (theme tokens)

- `cpp/theme.{h,cpp}` is the token layer: `Theme::tokens(level)` returns
  `ThemeToken{key, value, color}` — every colour (including derived shades) plus the shared metrics
  — and `styleSheet` builds from the same list. `--dump-theme` prints it for all four levels.
- Each standard primitive has **one global QSS definition** (type- or object-name-scoped); widgets
  must not carry static-colour `setStyleSheet` calls. A new colour belongs in `Theme::tokens`
  (and the QSS), never in a widget.
- Data-driven colour fills use `panels/color_swatch_widget.{h,cpp}` (`ColorSwatchWidget`, a
  `QPushButton` that paints its colour; keeps the `color` dynamic property).
- `scripts/gen-styleguide.py` regenerates the committed `design-system.html` from `--dump-theme`;
  run it after any theme change. `tst_design_system` (Qt Test) guards palette/token equality,
  primitive selectors, and the object-name/state contract.

## The C++ self-test (hand-rolled oracle, not Qt Test/CTest)

- `runSelfTest()` (`cpp/selftest.cpp`, one long sequential function) is called from `main.cpp`.
  GUI checks now grow in Qt Test suites (`cpp/tests/tst_*.cpp`, `ctest -R '^tst_'`); the self-test
  only shrinks (`scripts/check-selftest-budget.sh`).
- Emits one token per check on stderr:
  `pictura self-test: PASS|SKIP|FAIL <suite> <name> ...`, closed by
  `pictura self-test: SUMMARY passed=<n> failed=<n> skipped=<n>`.
- **The exit code is the failure identity.** `ST_FAIL(code, ...)` returns its code; codes run from
  `2` upward and are **append-only**, so they stay stable identifiers. Exit `0` = all passed.
- Macros: `ST_BEGIN` / `ST_PASS` / `ST_SKIP` / `ST_FAIL` / `ST_FINISH`. Names carry **no milestone**.
- Checks live in per-concern `selftest_*.cpp` TUs (registered in `cmake/sources/selftest.cmake`).
  `selftest.cpp` itself is the **single allowlisted** file with a fixed ceiling in
  `scripts/file-size-allowlist.txt` — add new checks to a `selftest_*.cpp`, never grow it.
- `scripts/report_tests.py` parses both self-test invocations' token streams and merges checks by
  `(suite, name)`.
- **Profile isolation**: `main.cpp` points `XDG_STATE_HOME` and `XDG_CONFIG_HOME` inside a temp dir, so the self-test never
  touches real preferences/recovery state; if that temp dir cannot be created the run aborts
  (exit 199) instead of falling back to the real store. The session store is
  `$XDG_STATE_HOME/kooka-pictura/state.json` (default `~/.local/state/kooka-pictura/state.json`).
  Every write stamps a per-launch `writerToken`/`writtenAt`; `saveSession` refuses a store another
  launch wrote at or after this launch started, and a refused frame save skips the workspace
  snapshot (`session-store-single-writer`).

## GPU interop

`crates/pictura-app/GPU-INTEROP-NOTES.md`: offscreen wgpu→readback→QImage works and QRhi imports
the wgpu VkDevice/image, but on-screen present via `QRhiWidget` is blocked. `--interop-probe`
requires a real platform Vulkan instance (not offscreen-compatible).
