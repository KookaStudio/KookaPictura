# Design

## Decoder

`crates/pictura-color/src/library.rs` owns the format and data model:

- `SpotBook { id, name, description, color_model, spot, page_size, page_key, entries }`
- `SpotEntry { ink_number, name, value: [f32; 3] }`, where `value` is CIELAB
  (D50) so nearest search is independent of the source model.
- `decode_acb(bytes)` validates the `8BCB` version-1 envelope, reads big-endian
  UTF-16BE strings, decodes RGB (sRGB → Lab), Lab (byte-quantized), and CMYK
  (ACB's inverted ink bytes → the bundled coated-CMYK profile → sRGB → Lab),
  skips empty-name dummy records, resolves `$$$/...=text` localization keys, and
  records the optional trailing `spflspot`/`spflproc`.
- Limits: 128 MiB input, 65,535 UTF-16 units per string, fixed component counts;
  every read is bounds-checked and returns `LibraryError` instead of panicking.
- `bundled_books()` decodes `assets/color-books/pictura-studio.dat` (Lab spot
  book) and `pictura-print.dat` (CMYK process book). Both are original project
  assets stored in the `.acb` layout; no third-party catalog data is bundled.

## Registry and bridge

`crates/pictura-app/src/cxxqt_object/color_management/books.rs` holds a
process-wide `RwLock<Vec<SpotBook>>` initialized from `bundled_books()`. The
existing `color_management` bridge exposes:

- `color_books() -> Vec<ColorBookRow>`
- `color_book_entries(index) -> Vec<ColorBookEntry>` with sRGB `0x00RRGGBB`
- `color_book_nearest(index, r, g, b) -> i32`
- `color_book_load(path) -> ColorBookLoadResult` (identical same-title books replace in place; different books with the same title get a numeric suffix)
- `color_book_clear_for_test()` / `color_book_restore_for_test()`

## Dialog

`ColorLibraryDialog` (`cpp/color_library_dialog.{h,cpp}`) is a modal dialog with
`colorLibraryBook`, `colorLibraryInk`, `colorLibraryPatches`,
`colorLibraryPreview`, `colorLibraryName`, `colorLibraryLoadBook`,
`colorLibraryOk`, and `colorLibraryCancel`. It starts on the entry nearest the
current picker color, selects by exact/prefix ink number or name while typing,
updates the preview on patch selection, and imports `.acb` through the shared
`getOpenFileName` seam. With no books it disables OK and shows the empty-state
message.

`ColorPickerDialog` enables **Color Libraries** when the registry is non-empty
(disabled with a clear tooltip otherwise), opens the dialog through `runDialog`,
applies the accepted color through `ColorPicker::applyColor`, and records
`spotBook`/`spotInkNumber`/`spotName`. A manual `colorChanged` clears that
metadata.
