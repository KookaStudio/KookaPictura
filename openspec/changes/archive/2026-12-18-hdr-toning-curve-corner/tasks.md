# Tasks

## 1. Engine

- [x] 1.1 `pictura_core::hdr`: `ToningCurve`, `ToningAxis`, `toning_histogram`, `toning_gain`; `HdrToningParams.curve`; validation.
- [x] 1.2 Pre-tone curve remap in `pictura_adjust::hdr_toning::local` and `pictura_filters::hdr_toning`.
- [x] 1.3 `pictura_render::hdr_toning_histogram` for the dialogs.

## 2. Bridge

- [x] 2.1 `curve` slice on `convert_depth_method`, `hdr_toning_preview`, `hdr_toning_apply`; `hdr_toning_histogram` free function.

## 3. UI

- [x] 3.1 `CurveWidget` per-point corners and EV ticks.
- [x] 3.2 `HdrToningCurvePage`; HDR Toning dialog and HDR Conversion dialog use it; presets reset the curve.
- [x] 3.3 Merge to HDR uses the page; `toneCorners` preset field with the legacy `toneCorner` mapping.

## 4. Tests and records

- [x] 4.1 Rust and Qt tests for every plan row.
- [x] 4.2 `PARITY.md`, `ROADMAP.md`, parity-gap register IMG-5.

## Local Adaptation roll-off

- [x] Share one continuous, monotone shoulder/toe roll-off (`pictura_core::local_adaptation_rolloff`) between the 8-bit filter and the f32 method, with regression tests.
