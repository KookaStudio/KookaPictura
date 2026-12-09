# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `vector_paste_pdf` | Put a PDF that fills a rectangle on the clipboard and choose Edit > Paste | Paste As opens with Smart Object, Pixels, Paths and Shape Layer all enabled | `tst_vector_paste::offersSupportedDestinations` |
| `vector_paste_no_paths` | Put a PDF that only draws an image inside a clip on the clipboard and choose Edit > Paste; separately read an image-and-clip page with the codec reader | Smart Object and Pixels are enabled and Paths and Shape Layer are disabled; the reader returns no subpaths | `tst_vector_paste::editableChoicesNeedPaintedPaths`, `pictura-codec::clips_and_images_are_not_outlines` |
| `vector_paste_raster` | Paste a system raster image, then an internal Pictura clip | The normal paste runs without the dialog | `tst_vector_paste::regularPasteIsUnchanged` |
| `vector_paste_paths` | Choose Paths for the 25×20 pt rectangle in a 100×50 px, 72 ppi document | The Work Path is active and holds one closed 4-anchor rectangle spanning (37.5, 15)–(62.5, 35); history grows by one; undo removes it | `tst_vector_paste::pastesWorkPath` |
| `vector_paste_shape` | Draw a Work Path, then choose Shape Layer for the same rectangle | A shape layer is the top layer; the canvas centre shows the foreground colour and the corners stay white; the Work Path is unchanged; history grows by one | `tst_vector_paste::pastesShapeLayer` |
| `vector_paste_scale` | Convert a 10×10 pt rectangle at 144 ppi for a 100×100 canvas | The outline is 20×20 px and centred at (50, 50) | `pictura-app::pdf_paths_follow_resolution_and_centre` |
| `vector_paste_painted_only` | Read a page with a `W n` clip, an image `Do`, a `cm`, and a Form XObject with a `/Matrix` that fills a rectangle; also read `c v y re` constructions and an over-limit stream | Only the form's rectangle is read, through both matrices; the curve operators keep their handles; an over-limit stream is refused | `pictura-codec::reads_painted_paths_through_forms_and_ctm`, `pictura-codec::curve_operators_keep_their_handles`, `pictura-codec::clips_and_images_are_not_outlines`, `pictura-codec::hostile_streams_are_bounded` |
| Paste Illustrator artwork from Illustrator | On macOS or Windows, copy artwork in Illustrator and paste it as Paths and as a Shape Layer in a build there | The outlines match the artwork; anchor placement may differ from CS6 (approximate) | manual: needs Illustrator on another OS; Linux CI has no Illustrator clipboard |

## Verification record

- `cargo clippy -p pictura-codec -p pictura_app --all-targets -D warnings`: clean.
- The five `artwork_paths` codec tests and `pdf_paths_follow_resolution_and_centre`: passed.
- `tst_vector_paste` (offscreen, Ghostscript present): 9 passed.
- `openspec validate --all --strict`, `check-test-plan.py`: passed.
