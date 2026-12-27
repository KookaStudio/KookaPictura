# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| bucket_default_tolerance | Open the Paint Bucket options bar with default options. | Tolerance shows 16. | `tst_fill_tools::paintBucketTool` |
| bucket_similar_outline | Click inside a closed `(212, 56, 217)` outline on `(218, 79, 223)` with default options. | The inside is filled; the outline and the outside keep their colours. | `tst_fill_tools::paintBucketStopsAtASimilarOutline` |
