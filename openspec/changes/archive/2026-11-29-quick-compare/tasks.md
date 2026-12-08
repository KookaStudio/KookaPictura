# Tasks

Write each group's tests alongside its code. Build once, after all code is
written (AGENTS.md workflow).

## 1. Baseline (Rust)

- [x] 1.1 Add the `tiles/quick_compare.rs` bridge (`Baseline` with its own
      `TilePyramid`, plus the `quick_compare_*` functions), register it in
      `bridge_sources.txt`, and store the baseline in `replace_document`.
- [x] 1.2 Add `quick_compare_baseline_shares_until_edit`,
      `quick_compare_crop_is_opened_composite`, and
      `quick_compare_crop_outside_baseline_is_null`.

## 2. Command and icon

- [x] 2.1 Add `view.quickCompare` to the catalogue, `const_names`,
      `NON_RECORDABLE`, both golden TSVs, and the regenerated `command_ids.h`.
- [x] 2.2 Add the `view.quickCompare` icon, its `the previous outline set-map.json` entry and its
      `pictura.qrc` row; add the command to `public_docs/menu-view.md`.

## 3. Canvas

- [x] 3.1 Move `WarpedTransformPreview` to its own header (a pure move).
- [x] 3.2 Add `QuickCompare` (`image_view_compare.{h,cpp}`): state, painting,
      input interception, and keys; hook it into `ImageView` paint, mouse and
      key handling.
- [x] 3.3 Add `QuickCompareBar` (`quick_compare_bar.{h,cpp}`).

## 4. Shell

- [x] 4.1 Toolbox footer grid with the Quick Compare button.
- [x] 4.2 `OptionsBar::showPage`; build the compare page.
- [x] 4.3 `frame_quick_compare.cpp`: the command, toolbox, tool-change exit,
      activation sync, and the canvas crop source.
- [x] 4.4 Register the new sources in `cmake/sources/*.cmake`.

## 5. Tests and trackers

- [x] 5.1 Add `tst_quick_compare` with every case in `test-plan.md`, and
      register it in `tests/CMakeLists.txt`.
- [x] 5.2 Update `ROADMAP.md` (tick Quick Compare) and `PARITY.md` (P-FLT-38 →
      Complete, plus the totals and baseline history).
- [x] 5.3 Build once, then run the Rust tests, `tst_quick_compare`,
      `tst_command_tree`, and the catalogue tests; then run `verify-fast`.
- [x] 5.4 Archive the change after the checks pass.
