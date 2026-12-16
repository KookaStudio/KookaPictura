# Tasks: appimage-update-metadata

## Tests

- [x] Python: `scripts/check-appimage-metadata.py --self-check` covering the scenarios in `test-plan.md`
- [x] Add the `appimage-metadata` check to `scripts/checks.toml`

## Packaging

- [x] `scripts/check-appimage-metadata.py`: desktop staging, update-info generation, desktop/zsync verification, self-check, tree check
- [x] `.github/workflows/appimage.yml`: install `zsync`, stage metadata, pack with `LDAI_UPDATE_INFORMATION`/`LDAI_VERSION`, verify metadata/zsync/embedded info, keep and upload `.AppImage.zsync`

## Close-out

- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
