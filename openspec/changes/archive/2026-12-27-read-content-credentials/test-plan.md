# Test Plan

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| Signed source and trust | Sign generated JPEG and PNG with a test CA-issued certificate. Inspect the same bytes with no trust anchors and then only that CA. | The SDK reports Valid without the root and Trusted with the matching root. | `pictura-app::signed_source_and_trust` |
| Failed integrity | Change bytes covered by the signature. | Invalid result and loss warning required. | `pictura-app::tampered_credentials` |
| Absent or unsupported | Inspect unsigned images, remote reference and unrelated bytes. | Distinct results and no network enabled. | `pictura-app::absent_or_unsupported_credentials` |
| Cancel credential loss | Open a generated raster with malformed credentials, inspect File Info, cancel Quick Export, then confirm and reopen. | Invalid source is readable, cancellation writes nothing and confirmation writes an unsigned PNG. | `tst_file_info::cancelCredentialLoss` |
| Remote reference on output | Sign generated JPEGs with remote-only and embedded-plus-remote manifests, open their metadata, and re-encode. | No remote reference remains on output and unrelated XMP survives. | `pictura-app::remote_reference_on_output` |
| Interactive output routes | Cancel each warning for Save, Save As, Save a Copy, Export As, Quick Export and Save for Web. | Each route stops before choosing or writing an output. | `tst_file_info::cancelCredentialLoss` |
| Preserve source metadata | Open a generated remote JPEG, then prepare metadata and document output copies. Try unrelated, ambiguous and duplicate provenance. | Source bytes and live XMP stay unchanged. Only explicit C2PA references disappear from output copies. | `pictura-app::remote_reference_on_output`, `pictura-app::preserve_ambiguous_provenance`, `tst_file_info::cancelCredentialLoss` |
| Noninteractive document save | Save the credential-bearing JPEG with interactive disabled and inspect its bytes. | Save succeeds without prompting and drops the credential link. | `tst_file_info::cancelCredentialLoss` |
| Successful document save | Export, attempt a failed save, save successfully, restore the original and revert, then save as PSD. | Only successful document writes suppress repeated Save warnings. Inspection remains available and revert resets the warning. | `tst_file_info::cancelCredentialLoss` |
| Stable compression | Exercise multi-buffer writes and sink failure. Compare codec golden outputs in standalone and workspace builds. | Writes match miniz and existing digests, and sink errors propagate. | `pictura-codec::streaming_deflate_preserves_bytes_and_errors`, `pictura-codec::psd_encodes_match_golden_digests`, `pictura-codec::raster_saves_match_golden_digests`, `pictura-codec::whole_image_saves_match_golden_digests` |
