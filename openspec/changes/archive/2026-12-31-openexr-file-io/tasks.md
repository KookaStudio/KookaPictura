# Tasks

## 1. Fixtures and tests

- [x] 1.1 Generate the OpenEXR fixtures with a writer independent of the `exr` crate, and record provenance.
- [x] 1.2 Write the codec and colour tests.
- [x] 1.3 Write the app Rust tests and the `tst_exr` Qt suite; update the save catalog tests.

## 2. Engine

- [x] 2.1 Add the `exr` dependency, licence notice, lockfile and flatpak sources.
- [x] 2.2 Add linear profiles, linearisation and the float display transform to `pictura-color`.
- [x] 2.3 Write the reader and document builder.
- [x] 2.4 Write the writer, `SaveKind::Exr`, the catalog row and the options.

## 3. Application

- [x] 3.1 Route Open, Revert and Place, with notices and refusal messages.
- [x] 3.2 Route Save, the memory gate cost and the dialog options.
- [x] 3.3 Convert profiled 32-bit documents to the display in float.
- [x] 3.4 Add the format row, filters, Open As row, options dialog and 32-bit refusal.

## 4. Integration

- [x] 4.1 Update PARITY P-FMT-21 and ROADMAP.
- [x] 4.2 Build, run the tests and gates, validate and archive.
