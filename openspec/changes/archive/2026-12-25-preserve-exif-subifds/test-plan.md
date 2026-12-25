# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `jpeg_psd_subifds` | Import JPEG APP1 and save through PSD to JPEG | Values and TIFF bytes survive | `pictura-codec::jpeg_psd_subifds` |
| `tiff_subifds` | Write and reopen II and MM TIFF | GPS and Interoperability values survive relocation | `pictura-codec::tiff_subifds` |
| `bad_subifd` | Corrupt pointer count and offset and export TIFF | Invalid child absent and sibling intact | `pictura-codec::bad_subifd` |
| `filtered_subifds` | Filter camera metadata for web | Both directories absent | `pictura-codec::filtered_subifds` |
| `safe_camera_metadata` | Import JPEG, TIFF, duplicate Photoshop EXIF and an existing PSD with a thumbnail, overlapping comment, geometry and MakerNote | Omit stale fields and preview bytes, preserve GPS and Interoperability | `pictura-codec::safe_camera_metadata`, `pictura-codec::embedded_camera_metadata` |
| `oriented_open` | Open JPEG with orientation 6 | Upright pixels and orientation 1 | `pictura-app::file_open_applies_jpeg_orientation_once` |
| `oversized_exif` | Save large TIFF camera metadata as JPEG | Skip oversized values and retain child directories where possible | `pictura-codec::oversized_exif` |
| `photoshop_exif_fallback` | Import TIFF containing only resolution and Photoshop EXIF | Photoshop EXIF remains selected | `pictura-codec::photoshop_exif_fallback` |
