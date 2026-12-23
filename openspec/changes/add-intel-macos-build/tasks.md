## 1. Workflow

- [x] Turn the `macos` job into an arm64/x86_64 matrix over `macos-15` and `macos-26-intel`.
- [x] Name the DMG and the artifact for each architecture, keeping the arm64 names.
- [x] Verify the architecture slice and the 13.0 deployment target of the mounted DMG's executable.
- [x] Let the release upload proceed when only the Intel leg failed, still uploading only the arm64 DMG.

## 2. Docs and verification

- [x] Document the Intel dry-run build in `DEVELOPING.md`.
- [x] Write `test-plan.md`.
- [ ] Confirm that both legs pass in a dispatched or Release PR run of the workflow.
