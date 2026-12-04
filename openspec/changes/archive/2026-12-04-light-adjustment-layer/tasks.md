# Tasks

## 1. Engine

- [x] 1.1 `pictura-core`: `LightParams`, `Adjustment::Light`, `AdjustmentKind::Light` (`"light"`), `kind()` arm; update the kind-count test
- [x] 1.2 `pictura-adjust`: `light.rs` kernel and validation; `basic.rs` uses it; 8-bit `apply` arm; native-depth arm
- [x] 1.3 `pictura-adjust` tests: ranges, identity, Pictura Raw equivalence, control direction, alpha, native depth; oracle table row (no equivalent)

## 2. Codec and render

- [x] 2.1 `pictura-codec`: `PkLt` in `ADJUSTMENT_KEYS`, `decode_light`/`encode`, `light_default`; round-trip and malformed tests
- [x] 2.2 `pictura-render`: catalogue row, block decode wiring, Properties page; update catalogue count tests; composite and GPU-decline tests

## 3. App

- [x] 3.1 Command manifest and command catalogue entries for Image > Adjustments > Light… and Layer > New Adjustment Layer > Light…; update the catalogue golden
- [x] 3.2 `adjustments.light` icon, map entry and qrc line
- [x] 3.3 Qt tests: layer creation, Properties edit and undo, Image dialog, reopen, panel grid and menu counts

## 4. Trackers and verification

- [x] 4.1 `ROADMAP.md` tick (#1517) and `PARITY.md` `P-FLT-41` row and totals
- [x] 4.2 `docs/dev/STATE.md` entry
- [ ] 4.3 Build once, run the gates, archive the change
