# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `tiff_paths_roundtrip` | Write a TIFF for a document with a Work Path, two saved paths and a clipping designation; decode tag 34377. | Resources 1025, 2000, 2001 and 2999 carry the same paths and designation. | `pictura-codec::tiff_paths_round_trip` |
| `tiff_paths_absent` | Write a TIFF with no paths; write one with only IPTC. | No path resources either way; the IPTC block still writes tag 34377. | `pictura-codec::tiff_without_paths_has_no_path_resources` |
| `tiff_paths_oracle` | Write a TIFF; Pillow reads tag 34377 and psd-tools parses each path resource. | Same ids, names, closed flags and anchors as the PSD path oracle. | `pictura-codec::psd_tools_reads_the_paths_in_tiff` |
| `tiff_paths_open` | Read a written TIFF's Photoshop block into a document and resolve it. | Work Path, saved paths and clipping designation match the written document. | `pictura-codec::tiff_paths_resolve_from_the_photoshop_block` |
