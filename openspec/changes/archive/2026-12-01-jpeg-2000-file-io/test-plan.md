# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| jp2-open | Decode independently generated JP2 fixture | Expected dimensions and RGBA | `pictura-codec::jp2_fixture_decodes` |
| j2k-open | Decode independently generated J2K fixture | Expected dimensions and RGB | `pictura-codec::j2k_fixture_decodes` |
| jp2-layouts | Decode independent grayscale, RGB and straight-alpha JP2 fixtures and grayscale/RGB J2K fixtures | Expected RGBA | `pictura-codec::jpeg2000_supported_layouts` |
| jp2-refusal | Decode truncated, over-budget, signed, high-precision, subsampled, unsupported-color and ambiguous-alpha inputs | Refusal | `pictura-codec::jpeg2000_refuses_invalid` |
| jp2-save | Save and reopen a transparent composite | RGBA equal | `pictura-codec::jp2_lossless_round_trip` |
| j2k-save | Save and reopen opaque pixels | RGB equal and codestream signature | `pictura-codec::j2k_lossless_round_trip` |
| j2k-flatten | Save and reopen transparent pixels | White composite | `pictura-codec::j2k_flattens_alpha` |
| jp2-workflow | Save and reopen through each Save As filter | Matching signature and pixels | `tst_image_import::jpeg2000SaveAndOpen` |
| jp2-save-failure | Abort after encoding with a pre-existing destination | Existing bytes unchanged | `pictura-codec::jpeg2000_guard_preserves_destination` |
| jp2-pdf | Export PDF using JPEG 2000 | JPXDecode codestream | `pictura-codec::pdf_jpeg2000_writes_codestream` |
| A supported file decodes to packed RGBA8888 | Open the JP2 fixture | Dimensions and RGBA match | `tst_image_import::jpeg2000SaveAndOpen` |
| image-import-pict-decode | Open a PICT fixture | Engine decodes it | `tst_image_import::pictOpens` |
| A Qt-decodable container unknown to the probe is imported | Open an unprobed Qt-supported image | It opens within budget | `tst_untrusted_input::qtDecodeStillProbesUnknownSignatures` |
| An undecodable file is refused | Attempt malformed import | No document is constructed | `tst_untrusted_input::qtDecodeRefusesShortInput` |
| The actual decoded allocation is capped | Decode an image exceeding the allocation cap | Import is refused | `tst_untrusted_input::qtDecodeRefusesSizesOverTheBudget` |
| The decoded rows are copied in bulk | Decode an image with distinct rows | Rows are passed without per-byte bridge calls | manual: copy granularity is an implementation property, not observable as pixels |
| Only the first frame is imported | Open a multi-frame image | First frame is used | `tst_image_import::firstFrameIsImported` |
