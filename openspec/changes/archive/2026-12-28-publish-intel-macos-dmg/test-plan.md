# Test plan

Asset selection runs in `tst_app_updater`. The release scenarios need
GitHub-hosted macOS runners and a real release tag.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| A release is cut | List the assets of the next release with `gh release view vX.Y.Z`. | Both DMGs are attached. | manual: needs a real release tag |
| The build is re-run for an existing tag | Dispatch `macos.yml` for a released tag. | Both DMGs are replaced. | manual: needs a real release and the macOS runners |
| The bundle declares its minimum OS | Read the minimum-OS check of both matrix legs. | `minos` is `13.0`. | manual: needs macOS `otool`; the workflow checks it |
| The DMG runs on a supported Mac | Run each DMG's self-test on a Mac of its architecture. | It exits 0 with `failed=0`. | manual: needs physical Macs |
| `intel-dry-run-artifacts` | Open a Release PR run. | Both DMG artifacts exist. | manual: needs the Actions artifact store |
| `intel-slice-and-minos` | Read the mounted-DMG step of the x86_64 leg. | `x86_64` and `minos` 13.0. | manual: needs the Intel runner |
| `intel-mounted-selftest` | Read the same step's self-test output. | `failed=0`. | manual: needs the Intel runner |
| `intel-published` | List the next release's assets. | `-macOS.dmg` and `-macOS-x86_64.dmg`. | manual: needs a real release tag |
| `intel-failure-isolated` | Inspect the `upload` job when an Intel leg fails. | The Apple Silicon DMG is still attached. | manual: needs a failing release run |
| `au_select_appimage` | Select from the release fixture. | The x86_64 AppImage. | `tst_app_updater::selectsAppImageAsset` |
| `au_select_appimage_aarch64` | Select from the release fixture. | The aarch64 AppImage. | `tst_app_updater::selectsAarch64AppImageAsset` |
| `au_select_deb_rpm_arm64` | Select from the release fixture. | The arm64 packages. | `tst_app_updater::selectsArm64DebAndRpmAssets` |
| `au_select_windows` | Select from the release fixture. | The setup executable. | `tst_app_updater::selectsWindowsSetupAsset` |
| `au_select_macos` | Select for arm64. | `-macOS.dmg`. | `tst_app_updater::selectsMacDmgAsset` |
| `au_select_macos_intel` | Select for x86_64. | `-macOS-x86_64.dmg`. | `tst_app_updater::selectsMacDmgAsset` |
| `au_select_missing` | Select for an unsupported architecture. | No asset. | `tst_app_updater::missingAssetFallsBackToReleasePage` |
