# Test plan

The change replaces the near-lossless path with true lossless AVIF. The codec
tests decode every file with the application's rav1d decoder; the Pillow
interop test self-skips when Pillow lacks AVIF support.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `avif-save-lossless` | Save 8-bit RGBA, 8-bit Gray, 16-bit RGB and 16-bit RGBA documents with Lossless and reopen them. | Every 8-bit colour and alpha sample equals the source; every 16-bit sample equals the source rounded to the 10-bit grid and scaled back. | `pictura-codec::avif_lossless_8bit_is_exact`, `pictura-codec::avif_lossless_10bit_is_exact` |
| `avif-save-lossy` | Encode at quality 30 and 90, and at 4:2:0 and 4:4:4. | q30 file is smaller; `av1C` records the subsampling; error within each quality's bound. | `pictura-codec::avif_lossy_quality_and_chroma` |
| `avif-save-interop` | Decode our 8-bit and 10-bit RGB, RGBA and Gray output with Pillow, including lossless RGBA and Gray. | Same size, mode and alpha; lossless output is exact; lossy output is within tolerance. | `pictura-codec::avif_output_reads_in_pillow` |
| `avif-save-metadata` | Save a document with a profile, EXIF and XMP, with embedding on and off; parse both files and read them with Pillow. | The first has `colr prof`, Exif and XMP items; the second has no profile. | `pictura-codec::avif_embeds_profile_exif_xmp` |
| `avif-save-deterministic` | Encode the same lossy and lossless documents twice. | Byte-identical files. | `pictura-codec::avif_encode_is_deterministic` |
| `avif-save-failure` | Save over an existing file with a failing write guard. | Error; destination bytes unchanged. | `pictura-codec::avif_guarded_save_preserves_destination` |
| `avif-workflow-import` | Open an AVIF, Open As AVIF on a `.dat` copy, and place it into a document. | Each shows the fixture's pixels with no Qt AVIF plugin. | `tst_avif::openOpenAsAndPlace` |
| `avif-options-dialog` | Choose AVIF in Save As, change Quality, Speed, Chroma and Lossless, and accept. | The label reads Lossless; Lossless disables Quality and Chroma; the lossless file reopens exactly; settings are remembered. | `tst_avif::optionsDialogDrivesSave`, `pictura-app::avif_save_options_parse_dialog_json` |
| `avif-options-cancel` | Cancel the AVIF Options dialog. | No file; path, modified state and history unchanged. | `tst_avif::optionsCancelWritesNothing` |
| `avif-plain-save` | Open an AVIF, edit it, and File > Save with Lossless remembered. | Rewritten as AVIF and the edited pixel reopens exactly. | `tst_avif::plainSaveReusesAvif` |
| `avif-external-interop` | Open saved 8-bit, 10-bit and transparent AVIF files in Firefox or Chrome and a desktop viewer. | Correct size, colours and transparency. | manual: needs independently installed browsers and viewers and a visual check |
