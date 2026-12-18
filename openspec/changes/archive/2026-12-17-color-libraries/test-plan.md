# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `acb_decode_models` | Generate Lab, RGB, and CMYK `.acb` books with a padding record and decode them. | Each real entry has the trimmed ink number, full name, and Lab value; the padding record is skipped. | `pictura-color::decodes_lab_book_and_skips_dummy_records`, `pictura-color::decodes_rgb_and_cmyk_models` |
| `acb_decode_strings` | Decode a book with `$$$/` header strings, `^R`/`^C`/`^T`, prefix/suffix, and a spot tail. | Resolved title/description/names and recorded spot kind. | `pictura-color::decodes_lab_book_and_skips_dummy_records` |
| `acb_invalid_safe` | Decode wrong signature, version, model, truncated, oversized, and trailing-garbage books. | Every case returns an error diagnostic without panic. | `pictura-color::malformed_books_fail_safely` |
| `library_bundled` | List the registry's books at startup. | Both independently authored sample books are present with their entry counts. | `pictura-color::bundled_books_decode`, `tst_color_library::bundledBooksDecode` |
| `library_import_acb` | Import a generated `.acb` through the bridge and load an invalid file. | Valid book is added; invalid file returns an error and leaves the count unchanged. | `tst_color_library::loadBookButtonImportsAcb`, `tst_color_library::invalidAcbIsRejected` |
| `library_nearest` | Query nearest entries by Lab. | The closest entry and its index are returned; an empty book returns none. | `pictura-color::nearest_finds_closest_lab_entry` |
| `color_library_dialog_open` | Open the dialog with a color matching an entry. | The matching book and nearest patch are selected. | `tst_color_library::initialSelectionIsNearest` |
| `color_library_ink_select` | Type an ink number into the ink field. | The matching patch is selected with its name and color. | `tst_color_library::inkNumberSelectsPatch` |
| `color_library_accept` | Open the picker, choose PS-06, and accept. | The picker color becomes the entry color and book/ink/name metadata is recorded. | `tst_color_library::acceptAppliesColorAndMetadata` |
| `color_library_cancel` | Cancel the dialog; separately accept then edit the hex field. | Cancel leaves the color and metadata unchanged; a manual edit clears metadata. | `tst_color_library::cancelLeavesColor`, `tst_color_library::manualEditClearsSpotMetadata` |
| `color_library_load_button` | Click Load Book with a generated fixture path. | The imported book is selected and its ink can be chosen. | `tst_color_library::loadBookButtonImportsAcb` |
| `color_library_empty` | Clear the registry, then build the picker and dialog. | The picker button is disabled with a clear tooltip and the dialog cannot be accepted. | `tst_color_library::emptyLibraryDisablesButton` |
