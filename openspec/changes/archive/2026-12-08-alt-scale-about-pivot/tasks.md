# Tasks

## 1. Tests first

- [x] 1.1 Rust tests in `impl_transform/scale_about_pivot.rs` named in
  `test-plan.md`.
- [x] 1.2 New Qt suite `tst_transform_alt_scale`, registered in the transform
  driver of `crates/pictura-app/cpp/tests/CMakeLists.txt`.

## 2. Engine bridge

- [x] 2.1 `scale_anchor` (D1); `gesture_scale` and `gesture_scale_base` take
  `alt`; `dispatch.rs` passes it in `Free` and `Scale`.

## 3. Shell

- [x] 3.1 `dragTransform` (D2) in `tool_transform.cpp`; `handleMoved` and
  `handleModifiers` call it; the press records `transformDragPos_`.

## 4. Trackers and verification

- [x] 4.1 Review `PARITY.md` / `ROADMAP.md` rows: no row covers handle
  modifiers; the Transforms row is already ticked.
- [x] 4.2 Build, run the affected suites, `verify-fast.sh`, then archive.
