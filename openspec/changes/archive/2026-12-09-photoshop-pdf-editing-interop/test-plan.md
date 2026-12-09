# Test plan

One row per spec scenario. Coverage names the automated test, or
`manual: <reason>` when it cannot be automated. Checked by
`scripts/check-test-plan.py`. The psd-tools oracle self-skips when psd-tools is
absent (CI installs it). The corpus test self-skips unless
`PICTURA_PDF_CORPUS` names a directory of Photoshop-saved PDFs (on the owner's
machine, `~/Downloads/PHOTOSHOP`). Those files are never committed.

Rows carried over from the unchanged scenarios of the modified requirement keep
their existing coverage.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `pdf_photoshop_piece_info` | Write a two-layer RGB doc with Preserve Editing on; resolve the page's `/PieceInfo` | `/Pictura` and `/AdobePhotoshop`; `/Private` has `CompositeImage`, `ImageResources`, `StandardImageFileData`, `StandardImageFileLength` = inflated length, and the five flags; composite has `/Predictor 2`; a doc with no resolution or global mask gets the 14-byte default `LMsk` and resource 1005 | `pictura-codec::pdf_photoshop_piece_info_is_written`, `pictura-codec::pdf_photoshop_data_is_never_empty_where_photoshop_reads` |
| `pdf_photoshop_data_rebuilds` | Write a pixel + type layer doc; `photoshop_psd` on the output; `read_psd` both it and `embedded_psd` | Same layer names, layer pixels, type text, resolution, composite | `pictura-render::pdf_photoshop_data_rebuilds_the_layers` |
| `pdf_photoshop_data_psd_tools` | Save the rebuilt PSD; open with psd-tools | Size, mode, and layer names match | `pictura-codec::pdf_photoshop_data_matches_psd_tools` |
| `pdf_photoshop_data_modes` | Write Gray, CMYK, Lab 8-bit and RGB 16-bit docs; rebuild | Mode, depth, and composite samples equal the source | `pictura-codec::pdf_photoshop_data_rebuilds_every_mode` |
| `pdf_photoshop_data_ceiling` | Write an Indexed doc, and an RGB doc with one alpha channel | Indexed: no `/AdobePhotoshop`; RGB: the rebuild has 3 channels, `/Pictura` PSD has the alpha | `pictura-codec::pdf_photoshop_data_leaves_the_ceiling_to_pictura` |
| `pdf_photoshop_data_encrypted` | Write with an open password; parse, decrypt, rebuild from `/AdobePhotoshop` | Two layers | `pictura-codec::pdf_photoshop_data_survives_encryption` |
| `pdf_photoshop_matches_reference` | With `PICTURA_PDF_CORPUS` set: for each PDF with `/AdobePhotoshop`, compare `/Private` keys, stream filters, predictor, and leading blocks with a written file; rebuild each reference | Same keys/filters/predictor; blocks start `Layr`, `LMsk`; every reference rebuilds with ≥ 1 layer | `pictura-codec::pdf_photoshop_layout_matches_the_reference_corpus` |
| `pdf_photoshop_opens_in_photoshop` | Save from Pictura a doc with a pixel layer, a type layer, and a hidden layer as Photoshop PDF (Preserve Editing on); open in Adobe Photoshop; edit the text; Save | Layers, names, and visibility shown; text editable; resave stays Photoshop PDF | manual: needs Adobe Photoshop, which CI cannot run (owner checks before P-FMT-10 moves to Y) |
| `pdf_embeds_psd` | Two-layer doc, Preserve Editing on | PieceInfo PSD stream decodes to two layers | `pictura-codec::pdf_embeds_psd_payload` |
| `pdf_reopen_layers` | Save, then `File > Open` the PDF | Same layers and composite | `tst_save_pdf::reopenRestoresLayers` |
| `pdf_layers_off` | Preserve on, Layers off | Embedded PSD has no layer tree | `pictura-codec::pdf_layers_off_embeds_flat_psd` |
| `pdf_spot_colors` | Document with one spot and one alpha extra channel; Preserve on, both options on | Embedded PSD carries both channels and both names | `pictura-codec::pdf_spot_payload_keeps_spot_and_alpha` |
| `pdf_spot_colors_off` | Same document, Spot Colors off | Embedded PSD drops the spot, keeps the alpha and its name | `pictura-codec::pdf_spot_payload_drops_spot_only` |
| `pdf_alpha_off_keeps_spot` | Same document, Alpha Channels off | Embedded PSD drops the alpha, keeps the spot under its name | `pictura-codec::pdf_spot_payload_drops_alpha_only` |
| `pdf_flat_warns` | Layered doc, Preserve off, confirm | Features warning before writing | `tst_save_pdf::preserveOffWarnsForLayers` |
| `pdf_open_foreign_refused` | Open a PDF without the payload | Fails; document unchanged | `pictura-codec::pdf_read_refuses_foreign_pdf` |
