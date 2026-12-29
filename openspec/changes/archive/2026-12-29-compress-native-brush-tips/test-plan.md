# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `preset_codec_tip_compressed` | Save a gradient tip, read it back, and read a set in the old raw layout. | The set is under a tenth of the pixels; both reads equal the original. | `pictura-codec::native_brush_tips_are_compressed` |
| `preset_codec_tip_bounds` | Read sets with short, invalid, empty, and oversized tips. | Every read fails without a large allocation. | `pictura-codec::native_brush_tips_reject_bad_compressed_data` |
