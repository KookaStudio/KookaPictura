# Tasks

## 1. OpenSpec

- [x] 1.1 Author the proposal, design, capability deltas and test plan.

## 2. Tests first

- [x] 2.1 Move the inline pattern tests to `crates/pictura-codec/src/patterns/tests.rs` with no behaviour change.
- [x] 2.2 Add the mode, depth, PackBits and indexed-palette import tests named in the test plan.
- [x] 2.3 Add `pat_export_round_trips` and `pat_export_reports_unrepresentable_entries`.
- [x] 2.4 Add `tst_preset_manager::savesPatternsAsAdobePat` to the Qt Test suite.

## 3. Codec import

- [x] 3.1 Resolve the colour-plane count for every documented pattern mode.
- [x] 3.2 Decode 1-, 16- and 32-bit channels and normalize them to bytes; keep the 8-bit ZIP path.
- [x] 3.3 Read indexed palettes and the optional standalone footer; honor the transparent palette index.
- [x] 3.4 Render each mode to RGBA8 and keep the existing bounds, cap and skip diagnostics.

## 4. Codec export

- [x] 4.1 Add `preset_library::encode_pat` with RGB/Grayscale records, 24 colour slots, two alpha slots and raw 8-bit planes.
- [x] 4.2 Export `encode_pat` from `preset_library` and dispatch `Format::Pat` in the app's `preset_encode_set`.
- [x] 4.3 Resolve `Payload::BuiltIn` Patterns entries through `pictura_render::builtin_pattern` before export.

## 5. Shell

- [x] 5.1 Offer `*.pat` in the Patterns Save Set filter and append the extension when the user omits it.

## 6. Trackers and verification

- [x] 6.1 Tick the `#1790` ROADMAP entries and refresh the `P-CLR-25` PARITY notes.
- [x] 6.2 Run `cargo fmt --all`, clippy, the Rust tests, `openspec validate --all --strict`, and the Qt preset-manager suite.
