# Tasks

## 1. Reader
- [x] 1.1 `dng/codecs.rs`: deflate, PackBits, lossy JPEG, integer and float predictors, half/FP24/f32 words
- [x] 1.2 `decode_plane` generic over the sample type; `levels::normalize` per-sample fetch; float white default and budget
- [x] 1.3 `read_linear_dng` takes the same codecs plus lossy JPEG
- [x] 1.4 `dng/cfa_colors.rs`: N-colour tags, projection, rewritten colour; `CfaPattern.reduction`

## 2. Demosaic
- [x] 2.1 N-colour bilinear plus projection; validation with a reduction

## 3. Writer
- [x] 3.1 `DngEncoding` and `dng/write/encode.rs`; tags per encoding; refusals

## 4. App
- [x] 4.1 `DngOptions.lossy`, bridge argument, linear for lossy and reduced CFAs
- [x] 4.2 Save Options `rawSaveLossy` with the compatibility gate; translations

## 5. Tests
- [x] 5.1 Builder encoders and `tests/camera_raw/dng_codecs.rs`
- [x] 5.2 Demosaic, writer unit, oracle and app Rust tests
- [x] 5.3 `tst_raw_open` cases

## 6. Close
- [x] 6.1 ROADMAP, PARITY, parity-gap register
- [x] 6.2 Archive the change

## 7. Review fixes (PR #1809)
- [x] 7.1 Row-streamed deflate, PackBits and uncompressed chunks; lossy frame charged to the budget
- [x] 7.2 `OpcodeList2` `MapTable` and `MapPolynomial` in both readers; corpus spots re-derived
- [x] 7.3 Ignore `Predictor` on compression 7 and 34892
- [x] 7.4 Non-RGB reduction rows scaled so clipped sensors reach white
- [x] 7.5 Save Image keeps a linear DNG source linear
