# Tasks

## 1. Reader

- [x] 1.1 `cfa_at_active_corner(area, width, height)` in `cr2.rs`: GBRG at the corner of a 5344 × 3516 plane, RGGB otherwise; unit test.

## 2. Colour

- [x] 2.1 Restore `Canon_EOS_600D` in `scripts/gen-camera-matrices.py` and regenerate the table.
- [x] 2.2 Add the 600D names to `TABLE_MODELS` and the lookup test.

## 3. Tests

- [x] 3.1 Integration test: a synthetic 5344 × 3516 CR2 reports GBRG at an even active corner.
- [x] 3.2 Corpus test scores the reported phase against the embedded preview.

## 4. Wrap-up

- [x] 4.1 `PARITY.md` P-FMT-46 and `ROADMAP.md` #1476 item.
- [x] 4.2 Build once, run the tests (with the downloaded corpus) and `verify-fast`; archive the change.
