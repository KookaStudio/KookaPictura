# Tasks

## Tests

- [x] `pictura-render` variable-instance tests over a generated variable font.
- [x] `tst_google_fonts`: catalogue, dialog, preview, install, restore, provenance, PSD round trip, missing-font route.
- [x] `gen-google-fonts-catalogue.py --self-check`, registered in `scripts/checks.toml`.

## Implementation

- [x] Engine: `fvar` named-instance pick, coordinates in `BundledText`, shared bytes, instance PostScript name.
- [x] `scripts/gen-google-fonts-catalogue.py` and `assets/google-fonts/catalogue.json` at a pinned commit; qrc and PROVENANCE.
- [x] `GoogleFontsCatalogue`, `GoogleFontsStore`, `GoogleFontsDialog`.
- [x] `type.browse.google.fonts` command: catalogue, goldens, ids, public docs, Type menu handler.
- [x] Startup restore; missing-font alert button.

## Spec and tracking

- [x] `ui/google-fonts-browser` and `tools/variable-font-instances` specs, design, and `test-plan.md`.
- [x] ROADMAP.md and PARITY.md rows (non-parity, #1442).

## Verification

- [x] Build, `tst_google_fonts`, `pictura-render` tests, `openspec validate --all --strict`, `check-test-plan.py`.
