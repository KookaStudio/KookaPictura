# Test Plan

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| Select a preview zoom level | Choose zoom presets and wheel zoom over a point in the viewport. | Percent follows the control and the cursor remains anchored within bounds. | `tst_jpeg2000_options::jpeg2000PreviewZoom` |
| Inspect a large document at actual pixels | View an image with fine detail at actual pixels and move the crop. | Native-sized visible crop retains fine detail and the full frame is never requested. | `tst_jpeg2000_options::jpeg2000PyramidDetail` |
| Save with custom encoder settings | Save using changed quality, tile dimensions, wavelet and packet order. | Codec headers and decoded output reflect the requested settings. | `pictura-codec::jpeg2000_custom_encoder_settings`, `tst_jpeg2000_options::jpeg2000EncoderOptions` |
| Choose JP2 inclusion options | Write with and without metadata and transparency. | JP2 carries the selected data and flattening yields a white matte. Save a Copy and a failed Save As leave the prior save settings intact. | `pictura-codec::jpeg2000_selected_metadata_and_alpha`, `tst_jpeg2000_options::jpeg2000CopyKeepsSaveSettings` |
| Cancel JPEG 2000 options | Cancel in Save As and Save a Copy and change the active document while dialog is open. | No destination changes and accepted options do not leak to a different document. | `tst_jpeg2000_options::jpeg2000PreviewCancel`, `tst_jpeg2000_options::jpeg2000PreviewTargetChange` |
| jp2-preview-layout | Open JPEG 2000 Save As options. | The resizable dialog covers the owner and shows a settings rail. | `tst_jpeg2000_options::jpeg2000PreviewLayout` |
| jp2-preview-zoom | Zoom small, large and thin documents and pan a large crop. | Controls remain bounded and the document stays clean. | `tst_jpeg2000_options::jpeg2000PreviewZoom`, `tst_jpeg2000_options::jpeg2000PyramidDetail` |
| jp2-preview-profile | Toggle profile embedding in JP2. | The output uses the checkbox without a second prompt. | `tst_jpeg2000_options::jpeg2000PreviewProfile` |
| jp2-preview-raw | Open raw options with palette, profile or transparency restrictions. | Applicable warnings and the preview matte are visible. | `tst_jpeg2000_options::jpeg2000PreviewRaw`, `tst_jpeg2000_options::jpeg2000PreviewMatte` |
| jp2-preview-cancel | Cancel each save flow. | Input and output remain unchanged. | `tst_jpeg2000_options::jpeg2000PreviewCancel` |
| jp2-preview-format | Use a suffix different from the chosen JPEG 2000 format. | Selected format wins. | `tst_jpeg2000_options::jpeg2000PreviewFormat` |
| jp2-preview-target | Change the active document while options are open. | A different document is never saved. | `tst_jpeg2000_options::jpeg2000PreviewTargetChange` |
| jp2-preview-visual | Open options and resize using native window chrome. | Preview, zoom and settings remain usable. | manual: inspect on a native desktop |
