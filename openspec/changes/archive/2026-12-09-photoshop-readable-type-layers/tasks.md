# Tasks

## 1. Tests

- [x] 1.1 Commit `crates/pictura-codec/tests/fixtures/photoshop_type_layout.txt` from the Photoshop CC 2015 sample, with its README row
- [x] 1.2 Write the layout, language, private-style, legacy and rect tests in `type_write/layout_tests.rs`
- [x] 1.3 Write the `PICTURA_PSD_CORPUS` corpus test

## 2. Writer

- [x] 2.1 Move the skeleton into `type_write/photoshop_layout.rs` with Photoshop's layout (D1)
- [x] 2.2 Integer `/Language` in skeleton and merge (D2)
- [x] 2.3 Write the `picturaTypeStyle` object; stop writing `FontFamily`, `FontStyle` and the unconfirmed feature keys; write `DLigatures` (D3)
- [x] 2.4 Rebuild earlier-Pictura blocks from the skeleton on re-author (D4)
- [x] 2.5 Zero `TySh` rectangle (D5)

## 3. Reader

- [x] 3.1 Apply `picturaTypeStyle` over the EngineData style; `DLigatures` with fallback; integer `/Language` 0 decodes to English: USA

## 4. Close-out

- [x] 4.1 Update existing tests that assert the old layout, and say why in the PR
- [x] 4.2 File the follow-up issue for the language index table (#1785)
- [x] 4.3 Owner's Photoshop check (manual row); add `Txt2` only if it fails (passed in CC 2015 for PSD and PDF; no `Txt2`)
- [x] 4.4 Review `PARITY.md` / `ROADMAP.md` (P-FMT-10 note updated; stays Partial for channels and Indexed/Duotone/Bitmap)
- [x] 4.5 `openspec validate --all --strict`; archive the change
