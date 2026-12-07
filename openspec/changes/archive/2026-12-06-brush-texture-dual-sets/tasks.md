# Tasks: brush-texture-dual-sets

## 1. Engine

- [x] 1.1 Add `pictura-paint/src/texture.rs`: `BlendMode`, `TextureDynamics`, `TextureTile`, `DualBrushDynamics`, `DualTrail`, `DualMask`.
- [x] 1.2 Put Texture and Dual Brush on `Dynamics`; add `noise` and `smoothing` to `StrokeConfig`; `tip::noise_edge`.
- [x] 1.3 Resolve the texture tile and the dual trail at stroke start; apply them, Noise, and Smoothing in the stroke and raster.
- [x] 1.4 Unit and stroke tests for every engine scenario.

## 2. Bridge

- [x] 2.1 Extend `PaintDynamics` and `PaintTip`; translate them in `tip_config`.
- [x] 2.2 Keep Noise and Smoothing strokes off the GPU path; record Noise and Smoothing in tool recordings.

## 3. Panel, presets, persistence

- [x] 3.1 Extend `BrushDynamics` and `PaintOptions`; clamp the new fields.
- [x] 3.2 Persist every new field in `tool_options_json.cpp`.
- [x] 3.3 Enable the six rows; build the Texture and Dual Brush pages; wire the toggles and padlocks.
- [x] 3.4 Reset unlocked Texture and Dual Brush on a preset; keep the pattern and scale under Protect Texture.
- [x] 3.5 Qt Test suite `tst_brush_texture_dual`.

## 4. Trackers

- [x] 4.1 Update `PARITY.md`, `ROADMAP.md`, and the parity-gap register.
