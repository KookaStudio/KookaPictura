# Tasks

## 1. Writer

- [x] 1.1 Add `crates/pictura-codec/src/pdf/photoshop.rs`: split a payload PSD into image resources, `StandardImageFileData` blocks (`Layr`, `LMsk`, tagged blocks re-padded to 4), and the interleaved composite (Raw or RLE image data, CMYK inverted); `None` outside Gray/RGB/CMYK/Lab 8/16.
- [x] 1.2 Wire it into `pdf/mod.rs`: add `/PieceInfo /AdobePhotoshop` beside `/Pictura`, with the composite XObject (predictor 2, device, Lab, or ICCBased space), the two streams, the length, and the five flags; drop the "not Pictura's layout" ponytail.

## 2. Tests

- [x] 2.1 Unit tests in `pdf/tests/photoshop.rs`: piece info, rebuild, every mode, ceiling, encryption, psd-tools oracle.
- [x] 2.2 Corpus test `pdf_photoshop_layout_matches_the_reference_corpus` gated on `PICTURA_PDF_CORPUS`.

## 3. Trackers and docs

- [x] 3.1 `PARITY.md` P-FMT-10 note, `ROADMAP.md`, and the WF-2 row of `docs/dev/doc-code-parity-gaps.md` (separate `TASK-ALLOWS-DOCS` commit) record the shipped subset and the ceiling; the row stays Partial until the owner's Photoshop check.
- [ ] 3.2 Archive the change with `openspec archive photoshop-pdf-editing-interop`.
