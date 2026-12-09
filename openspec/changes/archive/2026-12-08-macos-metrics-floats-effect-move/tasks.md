# Tasks

## 1. Tests first

- [x] 1.1 `tst_debug_toolset::macCountersConvertToReadings` (dbg_macos_convert)
  and `tst_debug_toolset::liveMacosSourcesFillRows` (dbg_live_macos); narrow
  `platformWithoutProcKeepsPortableMetrics` to hosts that are neither Linux nor
  macOS.
- [x] 1.2 `tst_document_float::floatOnMacosIsNormalLevelChild`
  (dtw_float_macos_level).
- [x] 1.3 `pictura-app::a_move_damages_a_drop_shadow_before_and_after`
  (mmb_effect_damage) in `cxxqt_object/tests/move_memory.rs`.

## 2. Pictura Metrics on macOS

- [x] 2.1 `debug_toolset_macos.{h,cpp}`: `MacCounters`, `macReadings`, and the
  `Q_OS_MACOS` `readMacCounters`; register in `cmake/sources/dialogs.cmake`.
- [x] 2.2 `readDebugSources()` dispatches to the macOS reader.
- [x] 2.3 `DebugSnapshot::processSwapKnown` / `contextSwitchesKnown`; the panel
  shows `n/a` for unknown rows.

## 3. Floating document stacking on macOS

- [x] 3.1 `native_window_macos.{h,cpp}`: `attachAsNormalChild` and the
  `available` / `level` / `hidesOnDeactivate` / `parentIs` probes; register in
  `cmake/sources/documents.cmake`.
- [x] 3.2 `DocumentFloatWindow` sets `WA_MacAlwaysShowToolWindow` and attaches
  after each show on macOS.

## 4. Move damage with effects

- [x] 4.1 `move_reach` uses `content_influence` for a layer with effects.

## 5. Close out

- [x] 5.1 Build once; run the touched suites, `verify-fast.sh`, and
  `openspec validate --all --strict`.
- [x] 5.2 Review `ROADMAP.md` / `PARITY.md`; archive the change.
