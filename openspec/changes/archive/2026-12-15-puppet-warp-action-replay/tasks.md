## 1. Scenario coverage

- [x] 1.1 Add the Rust encode/decode tests and the Qt record, replay, relative, modal, and refusal tests named in `test-plan.md`.

## 2. Implementation

- [x] 2.1 Add `puppet_warp/replay.rs` with the versioned relative encoding, validation, and headless replay.
- [x] 2.2 Bridge `puppet_warp_record`, `puppet_warp_seed`, and `puppet_warp_replay`.
- [x] 2.3 Seed the editor from recorded params and emit `puppetWarpCommitted` on Apply.
- [x] 2.4 Register the Puppet Warp context handler (UI and modal) and executor, and record committed sessions.
- [x] 2.5 Add `CommandRegistry::refuseReplay` for named executor refusals.
- [x] 2.6 Tick Action replay in `ROADMAP.md` and `PARITY.md`.

## 3. Verification

- [x] 3.1 Build once and run focused Rust and Qt checks under the build lock.
- [x] 3.2 Run `openspec validate --all --strict` and the fast verification gate.
