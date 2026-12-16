# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `aim_desktop_metadata` | Stage the real desktop entry for `x86_64` and `aarch64` at version `0.5.0`; verify both AppDir desktop paths in the workflow | All five `X-AppImage-*` keys match with no duplicates, and the workflow verifies root and `usr/share/applications` entries | `check-appimage-metadata::test_stage_desktop_fields`, `check-appimage-metadata::test_workflow_wires_metadata` |
| `aim_version_build_time` | Stage with `0.5.0` and with `0.0.0~pr1873`; inspect the committed desktop entry | No hardcoded `X-AppImage-Version`; each staged entry carries the build version | `check-appimage-metadata::test_desktop_version_is_build_time` |
| `aim_invalid_metadata` | Stage with no `[Desktop Entry]`, empty/newline version, and whitespace arch | Staging raises an error | `check-appimage-metadata::test_stage_rejects_invalid_input` |
| `aim_update_info` | Generate update information for `x86_64` and `aarch64`; pass malformed owner and empty repo | Exact `gh-releases-zsync` string with KookaStudio, KookaPictura, latest, and the arch-specific zsync filename; malformed inputs rejected | `check-appimage-metadata::test_update_information_patterns` |
| `aim_zsync_generated` | Verify a valid `.zsync` header and mutated Filename/SHA-1; inspect the workflow pack step | Valid header passes, bad headers fail; workflow installs zsync, sets `LDAI_UPDATE_INFORMATION`/`LDAI_VERSION`, and checks embedded update info | `check-appimage-metadata::test_verify_zsync_header`, `check-appimage-metadata::test_workflow_wires_metadata` |
| `aim_zsync_published` | Inspect the workflow artifact and release upload patterns | Both include `KookaPictura-*.AppImage.zsync` beside the AppImage | `check-appimage-metadata::test_workflow_wires_metadata` |
| Release asset upload on GitHub | Run `appimage.yml` for a real tag and download the `.AppImage.zsync` beside both AppImages | The `.zsync` asset is attached to the release for each architecture | manual: requires a GitHub Release workflow run |
