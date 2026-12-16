# Tasks: smart-filter-blending-options

## Tests

- [x] Rust: every `pictura-codec`, `pictura-render`, and `pictura-app` test named in `test-plan.md`
- [x] Qt Test: the new cases in `tst_layers_smart_filters`

## Engine

- [x] `pictura-core`: `SmartFilter` blend mode and opacity fields
- [x] `pictura-codec`: parse/author `blendOptions`; `set_smart_filter_blending`; preserve on attach/replace
- [x] `pictura-render`: Fade-semantics per-filter blending; baked preview; chain cache key

## App

- [x] `layers_smart_filters`: mode/opacity getters, mode gating, preview/apply/cancel bridge
- [x] `SmartFilterBlendingDialog` and enabled Layers panel menu item
- [x] C++ dialog registered in `cmake/sources/filters.cmake`

## Close-out

- [x] `ROADMAP.md`, `PARITY.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
