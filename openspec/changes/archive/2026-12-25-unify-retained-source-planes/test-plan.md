# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `source_equal` | Reallocate identical RGB for Lab and CMYK composites and layers with noncanonical source encodings. Save PSD and PSB and inspect decoded source samples. | Both retain the original samples exactly. | `pictura-codec::equal_pixels_keep_source_encoding` |
| `source_stale` | Keep CMYK working identities fixed. Reject an unrelated RGB snapshot and compare store equality. Change plates and profile independently. Compare each save with a save after clearing cache evidence. | Unrelated RGB cannot seed the cache. Equality ignores cache metadata. Both saves agree with conversion under the active profile and reject mismatched plates. | `pictura-codec::stale_cmyk_evidence_cannot_select_planes` |
| `source_native` | Move one layer or edit a channel in paired 16-bit and 32-bit layers. Save and inspect samples. | Changed channels widen from current bytes. The compatible sibling retains low bits or float values exactly. | `pictura-codec::native_reuse_checks_geometry_and_pixels` |
| `source_mode` | Save before and after a grouped Indexed layer edit and flat Bitmap, Duotone and legacy Multichannel composite edits. Include odd-width Bitmap rows and both legacy plate counts. | Matching saves retain mode and source bytes. Edited saves carry working pixels in the fallback mode. | `pictura-codec::mode_eligibility_tracks_pixel_edits` |
