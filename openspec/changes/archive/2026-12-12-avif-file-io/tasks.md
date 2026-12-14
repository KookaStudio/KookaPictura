# Tasks

## 1. Tests and fixtures

- [x] 1.1 Generate the AVIF fixtures with ffmpeg/libaom: 8-bit 4:2:0 and 4:4:4, 10-bit, 12-bit, alpha, premultiplied alpha, mono 8 and 10, grid, irot, imir, clap, ICC, CICP P3/PQ/HLG, Exif/XMP, sequence-only, and HEIC-brand. Add a README recording provenance.
- [x] 1.2 Write the codec tests in `pictura-codec/tests/avif.rs` and `pictura-color::from_cicp_matches_known_spaces`.
- [x] 1.3 Write the app Rust tests: profile policy, options JSON and decode_import routing.
- [x] 1.4 Write the `tst_avif` Qt suite and register it in CMake.

## 2. Codec

- [x] 2.1 Add the `rav1d` and `rav1e` dependencies (no asm) and the `deny.toml` entries.
- [x] 2.2 Add `Profile::from_cicp` to `pictura-color`.
- [x] 2.3 Write the AVIF container reader, the rav1d wrapper, YUV→RGB conversion and the document builder.
- [x] 2.4 Write the rav1e encoder, the container writer and metadata, plus `SaveKind::Avif`, the catalog row and the options fields.

## 3. Application

- [x] 3.1 Route Open, Revert, Place and the headless path through `is_avif`, with profile policy and source format `avif`.
- [x] 3.2 Add the save routing, embed profile and memory gate cost.
- [x] 3.3 Add the C++ format row, Open filters and Open As row; move the options-dialog switch out of `import_save_save.cpp`; add `AvifOptionsDialog` and its JSON.
- [x] 3.4 Update PARITY P-FMT-24 and ROADMAP.

## 4. Integration

- [x] 4.1 Build and run the tests, gates and openspec validation, then archive the change.
