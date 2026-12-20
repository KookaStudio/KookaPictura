# Tasks

## 1. Tests first

- [x] 1.1 Add `pictura-core` unit tests for high-depth extra-channel sample helpers (16/32 storage, append, replace, remove).
- [x] 1.2 Add `pictura-select` unit tests for widening/narrowing selection samples, native combine operations, and complement.
- [x] 1.3 Add `pictura-app` bridge tests for Save/Load Selection on 16/32-bit channels, Selected Areas, undo restoration, New/Delete/Move/sense-toggle native synchronization.
- [x] 1.4 Add `pictura-codec` tests for 16/32-bit extra-channel PSD/PSB round-trip and the `psd-tools` oracle.
- [x] 1.5 Write `test-plan.md` mapping every scenario to its automated test or a justified manual check.

## 2. Engine

- [x] 2.1 Add `Samples` range/append/remove helpers in `pictura-core`.
- [x] 2.2 Add `Document` native extra-channel helpers in `pictura-core`.
- [x] 2.3 Add high-depth selection conversion, native combine, and native complement helpers in `pictura-select`.
- [x] 2.4 Verify codec read/write paths use the retained native extra-channel samples for edited high-depth channels.

## 3. Rust bridge

- [x] 3.1 Update Save Selection to write/combine high-depth channels at native precision.
- [x] 3.2 Update Load Selection to narrow high-depth native samples (after Selected Areas complement).
- [x] 3.3 Update New Channel, Delete Channel, Transform Channel, and sense toggle to keep native samples in sync.
- [x] 3.4 Keep `Channel` and `Selection` 8-bit; document the high-depth semantics on `to_channel` / `from_channel` and new helpers.

## 4. Verification and close-out

- [x] 4.1 `cargo fmt --all` and `cargo clippy --workspace --all-targets -- -D warnings`.
- [x] 4.2 Run affected engine and app tests.
- [x] 4.3 `openspec validate --all --strict`.
- [x] 4.4 Update `docs/dev/doc-code-parity-gaps.md`, `ROADMAP.md`, and `PARITY.md` for #1331 in a `TASK-ALLOWS-DOCS` commit.
- [x] 4.5 Archive `high-depth-alpha-channels` in the same change.
