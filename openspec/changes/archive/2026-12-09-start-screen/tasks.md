# Tasks

## Tests

- [x] `tst_start_screen`: visibility, layout, buttons, double-click, recent list, recent open, fonts.

## Implementation

- [x] Bundle Cantarell Light and Cinzel Black with their OFL texts and provenance.
- [x] `StartScreen` widget: painted card, buttons, Recent Files rows.
- [x] `ImportSaveCoordinator::recentFilesChanged` and `PicturaMainWindow::installStartScreen`.
- [x] German and Finnish "Recent Files" translations.

## Spec and tracking

- [x] `ui/start-screen` spec and `test-plan.md`.
- [x] Add the start screen to ROADMAP.md and PARITY.md as a non-parity, owner-requested feature.

## Verification

- [x] Build, `tst_start_screen`, `openspec validate --all --strict`, `check-test-plan.py`.
