# Tasks

## 1. Decoder

- [x] 1.1 `ljpeg`: `header()`, subsampled frame parsing, `decode_subsampled` with LibRaw's chained luma prediction; `frame()`/`decode()` keep refusing subsampled frames.

## 2. Reader

- [x] 2.1 `cr2_sraw.rs`: `is_cr2_sraw`, `read_cr2_sraw` (size rules, slice fill, chroma interpolation, both YCbCr formulas, `sraw_mul`, normalization, colour tags).
- [x] 2.2 `is_linear_raw` / `read_linear_raw`; `decode_raw_source` and the app's DNG save route sRAW through them; exports.

## 3. Tests

- [x] 3.1 Synthetic sRAW CR2 builder and encoder; codec tests for every plan row.
- [x] 3.2 App test `sraw_saves_linear`.
- [x] 3.3 Opt-in corpus test; LibRaw bit-exact check on the 33 samples (dev script, result in PR).

## 4. Records

- [x] 4.1 `assets/PROVENANCE.md` LibRaw port entry; `PARITY.md` and `ROADMAP.md` rows for #1875.
- [x] 4.2 Validate and archive the change.
