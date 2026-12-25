# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `jpeg_psd_subifds` | Import JPEG APP1 and save through PSD to JPEG | Values and TIFF bytes survive | `pictura-codec::jpeg_psd_subifds` |
| `tiff_subifds` | Write and reopen II and MM TIFF | GPS and Interoperability values survive relocation | `pictura-codec::tiff_subifds` |
| `bad_subifd` | Corrupt pointer count and offset and export TIFF | Invalid child absent and sibling intact | `pictura-codec::bad_subifd` |
| `filtered_subifds` | Filter camera metadata for web | Both directories absent | `pictura-codec::filtered_subifds` |
