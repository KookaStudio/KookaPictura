# Test plan

The `publish-manifests` tests push to local bare git repositories and use a fake
GitHub API; they contact no service.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `pmp_scoop` | Publish `0.5.0`, then `0.6.0`, to an empty bare repository | `bucket/kooka-pictura.json` equals the bundle's file each time; two commits | `publish-manifests::test_scoop_publishes` |
| `pmp_aur` | Publish `0.5.0` to an empty bare repository | `master` has one commit holding both files, equal to the bundle's | `publish-manifests::test_aur_publishes` |
| `pmp_winget` | Publish against a fake API without the version | Branch at upstream's head, one commit with the three manifests, one PR to `microsoft/winget-pkgs` | `publish-manifests::test_winget_opens_pull_request` |
| `pmp_refused` | Publish a prerelease, and a bundle without its manifests | Each fails with a message; the repository stays empty and the API is not called | `publish-manifests::test_refused_input` |
| `pmp_repeat` | Publish the same scoop and AUR version twice | One commit in each repository | `publish-manifests::test_repeat_is_a_no_op` |
| `pmp_no_downgrade` | Publish `0.10.0`, then `0.9.0`, to scoop and the AUR | The second run fails; `0.10.0` stays | `publish-manifests::test_refuses_downgrade` |
| `pmp_winget_repeat` | Publish with the version upstream, then with an open PR | Only read requests are made | `publish-manifests::test_winget_repeat_is_a_no_op` |
| `pmp_winget_retry` | Publish with a leftover branch and no open PR | The branch is deleted and recreated, and the PR opened | `publish-manifests::test_winget_recreates_stale_branch` |
| `pmp_no_secret` | Run each channel with an empty `PUBLISH_SECRET` | A `::notice` names the channel; exit code 0 | `publish-manifests::test_missing_secret_is_skipped` |
| `pmp_release_wiring` | Check both workflows; mutate `needs`, `fail-fast`, and a secret | The tree passes and each mutation is reported | `publish-manifests::test_release_wiring` |
| `pmm_winget` | Generate for `v0.5.0`; read the three winget files | Unchanged by this change | `package-manifests::test_winget_manifests` |
| `pmm_scoop` | Generate for `0.5.0`; parse the scoop manifest | Unchanged by this change | `package-manifests::test_scoop_manifest` |
| `pmm_aur` | Generate for `v0.5.0`; source the PKGBUILD and run `package()` | The installed `package-method` marker reads `aur`; the rest is unchanged | `package-manifests::test_aur_package`, `package-manifests::test_aur_package_modes` |
| `pmm_aur_modes` | Run `package()` over a tree with `0700` directories and a `0666` file | Normalized modes, including the marker | `package-manifests::test_aur_package_modes` |
| `pmm_refused` | Generate with a missing asset and malformed versions | Unchanged by this change | `package-manifests::test_refused_input` |
| `au_aur_hint` | Show the banner for an AUR build; select an asset for x86_64 and aarch64 | `yay -S kooka-pictura-bin` and the release page are shown; no asset | `tst_update_preferences::aurShowsUpdateCommand`, `tst_app_updater::aurUsesPackageManager` |
| `au_detect_env` | Set each sandbox variable | Unchanged by this change | `tst_app_updater::detectsEnvironmentMarkers` |
| `au_detect_package_marker` | Detect with each marker, including `aur` | The matching method | `tst_app_updater::detectsPackageMarkers` |
| `au_detect_path` | Detect under `/opt/kooka-pictura` with a package database entry | Unchanged by this change | `tst_app_updater::detectsLinuxPackages` |
| `au_detect_windows` | Detect with and without the install marker | Unchanged by this change | `tst_app_updater::detectsWindowsInstallKinds` |
| `au_detect_development` | Detect with no marker | Unchanged by this change | `tst_app_updater::detectsDevelopmentBuild` |
| First publish to each service | Add the three secrets, then `gh workflow run publish-manifests.yml -f tag=vX.Y.Z` for a release that carries the bundle | A winget PR that passes validation, a commit in the bucket, and the package page on the AUR | manual: needs maintainer accounts and publishes to third-party services |
| AUR install | `makepkg -si` on Arch, then open About | The package method reads `AUR package` | manual: needs an Arch Linux machine and a release built with this change |
