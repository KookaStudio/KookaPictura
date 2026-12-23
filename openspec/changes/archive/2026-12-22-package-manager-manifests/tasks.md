# Tasks: package-manager-manifests

## Tests

- [x] Python: `scripts/package-manifests.py --self-check` covering the scenarios in `test-plan.md`
- [x] Add the `package-manifests` check to `scripts/checks.toml`

## Packaging

- [x] Templates under `packaging/package-managers/` for winget, scoop, and the AUR
- [x] `scripts/package-manifests.py`: generate, self-check, tree check
- [x] `.github/workflows/package-manifests.yml` and its call from `release-please.yml`

## Close-out

- [x] `DEVELOPING.md` release section and `ROADMAP.md` rows, with follow-up issues for publishing and the Homebrew cask
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
