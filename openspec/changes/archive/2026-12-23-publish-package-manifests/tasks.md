# Tasks: publish-package-manifests

## Tests

- [x] `scripts/publish-manifests.py --self-check` covering the `pmp_*` scenarios, registered in `scripts/checks.toml`
- [x] Qt tests for the AUR package method and its banner command

## Publishing

- [x] `scripts/publish-manifests.py` for winget, scoop, and the AUR
- [x] `.github/workflows/publish-manifests.yml` and its call from `release-please.yml`

## AUR package method

- [x] `PackageMethod::Aur` in `update_package.*`
- [x] The PKGBUILD writes the `aur` marker

## Close-out

- [x] `DEVELOPING.md` setup steps and the `ROADMAP.md` row
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
