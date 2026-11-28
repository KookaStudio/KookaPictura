# Tasks

## 1. Planned Qt coverage

- [x] 1.1 Write the `tst_navigator_panel` suite with the cases named in `test-plan.md` and register it in the `ui` driver.

## 2. Shared guide colours

- [x] 2.1 Move `kGuideColors`, `swatchIcon`, and `colorCombo` from `preferences_dialog.cpp` into `guide_colors.{h,cpp}` (a pure move), and register the files in `cmake/sources/dialogs.cmake`.

## 3. Navigator panel

- [x] 3.1 Replace Fit/100% and the read-only label with the zoom box, the Zoom Out / Zoom In buttons, and their bound-aware enablement.
- [x] 3.2 Add thumbnail gestures: grab-offset proxy drag, click outside to recentre, and the Ctrl-drag zoom area.
- [x] 3.3 Add the proxy colour: a session key, painting, the Panel Options dialog, and a panel-menu hook registered by the panel host.

## 4. Integration

- [x] 4.1 Update ROADMAP.md, PARITY.md, and the PAN-12 row of the parity-gap register.
- [x] 4.2 Build and run `tst_navigator_panel`, `tst_shared_widgets`, `tst_view_menu` (moved guide colours), `tst_edit_refresh` and `tst_present_cache` (Navigator users), the headless self-test, and the non-compiling verify-fast guards.
