# Tasks: color-settings-full-dialog

## Tests

- [x] Rust: `pictura-color::gray_builtin_profiles_parse`
- [x] Rust: `pictura-codec::csf_extension_round_trips`
- [x] Rust: `pictura-app::installed_profiles_filter_space_and_bidirectionality`
- [x] Rust: `pictura-app::csf_save_load_round_trips_private_settings`
- [x] Rust: `pictura-app::csf_load_missing_profile_uses_placeholder`
- [x] Qt Test: new cases in `tst_color_settings`

## Engine

- [x] `pictura-color`: Gray Gamma 1.8, sGray, Dot Gain profiles; bidirectional tag check
- [x] `pictura-codec`: `PtCs` extension accessors, excluded from unsupported keys

## App

- [x] Profile catalogue and installed ICC discovery
- [x] CSF save/load bridge and private extension mapping
- [x] Color Settings dialog: Gray/Spot combos, Gray policy, More Options profiles, Save/Load
- [x] Preferences and frame wiring for profile ids, Gray policy, and view CMYK bytes

## Close-out

- [x] `ROADMAP.md`, `PARITY.md`, `docs/dev/doc-code-parity-gaps.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, archive
