## 1. Scenario coverage

- [x] 1.1 Migrate all dialog-driven Puppet Warp Qt cases to the workspace canvas and options bar, preserving pin, control, shortcut, apply, cancel, and undo coverage. Add scenarios for rotated viewport mapping, near-limit defaults, preview footprint clearing, mask/effect reach, and teardown.

## 2. Implementation

- [x] 2.1 Integrate the workspace session, pointer and key handling, and pending transform lifecycle.
- [x] 2.2 Present a bounded document composite preview with previous-presentation replacement and the full displayed viewport fallback, and expose the options bar controls with the near-limit Expansion fallback.
- [x] 2.3 Update user documentation and preserve archive and tracker continuity.

## 3. Verification

- [x] 3.1 Run focused Rust and Qt checks in the assigned Docker lane.
- [ ] 3.2 Complete the manual desktop gesture smoke.
