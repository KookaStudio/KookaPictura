# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `preset_codec_import` | Decode generated libraries of every format. | Order, names, and payloads match. | `pictura-codec::preset_libraries_decode_supported_payloads` |
| `preset_codec_partial` | Decode usable entries next to unsupported ones. | Usable entries survive and the rest are reported. | `pictura-codec::preset_libraries_report_partial_import` |
| `preset_codec_invalid` | Decode wrong types, versions, lengths, and truncated data. | A bounded error; no panic. | `pictura-codec::preset_libraries_reject_invalid_input` |
| `preset_codec_abr_versions` | Decode a generated library of each version and subversion, then of four unknown versions. | Name and pixels match with no reports; unknown versions are named in the error. | `pictura-codec::abr_versions_decode_sampled_tips` |
