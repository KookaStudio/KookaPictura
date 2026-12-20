# Tasks

## 1. Opcode engine
- [x] 1.1 `dng/opcodes/` module: parser for all 13 DNG 1.4 opcodes, limits, skipped names, `Sample` trait, bounds walk
- [x] 1.2 `values.rs`: map, delta, scale and gain-map opcodes
- [x] 1.3 `bad_pixels.rs`: constant and list fixes over a bit mask
- [x] 1.4 `warp.rs`: rectilinear and fisheye warps, radial vignette

## 2. Readers and demosaic
- [x] 2.1 `read_dng` and `read_linear_dng`: lists 1 and 2, list 3 bounds, crop intersection, `DngOpcodes`
- [x] 2.2 `demosaic` applies list 3 within the budget; vendor readers carry empty opcodes
- [x] 2.3 `RawSource.skipped_opcodes`

## 3. Writer and Save Image
- [x] 3.1 `DngWrite.opcode_list3`, tag 51022, refusal below DNG 1.3
- [x] 3.2 App `read_image`: keep list 3, linear below DNG 1.3, Full Size preview

## 4. Dialog
- [x] 4.1 `photo_info` `skipped_opcodes` row
- [x] 4.2 `rawOpcodeWarning` label; translations

## 5. Tests
- [x] 5.1 Opcode unit tests and `tests/camera_raw/dng_opcodes.rs`
- [x] 5.2 Writer, Save Image and photo-info Rust tests
- [x] 5.3 `tst_raw_open` warning case; fixture gains opcode lists
- [x] 5.4 Corpus test over the downloaded samples

## 6. Close
- [x] 6.1 ROADMAP, PARITY, parity-gap register
- [x] 6.2 Archive the change
