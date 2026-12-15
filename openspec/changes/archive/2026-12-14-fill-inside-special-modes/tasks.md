# Tasks

## 1. Engine

- [x] 1.1 `BlendMode::fill_inside` and `blend_fill` in `pictura-core/src/blend.rs`
- [x] 1.2 `blend_parts_row_fill` in `composite_rows.rs`; `blend_into_row_ctx` and the legacy oracle pass Fill into the blend for the eight modes
- [x] 1.3 The WGSL `cs_main` pixel and adjustment branches apply the same rule
- [x] 1.4 Record the fill-inside rule in `docs/05-layers/blend-modes.md`
- [x] 1.5 Add the `compositing/blend-modes` requirement

## 2. Tests

- [x] 2.1 `pictura-core` `blend::fill_tests`: set, identities, Hard Mix ramp, neutral pulls
- [x] 2.2 `pictura-render` `tests::fill_inside`: formula, smoothness, Fill vs Opacity, Fill 0, transparency
- [x] 2.3 `gpu_parity` `layers::fill_inside_modes_match_cpu`
