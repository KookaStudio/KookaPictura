# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Click the tiled source before accepting | Tile two RGB images, open Match Color, select the other document, click its canvas and accept | The target stays active and gains one adjustment, the source pixels and history stay unchanged, and the target still accepts sampling | `tst_match_color::tiledSourceClickKeepsTarget`, `tst_match_color::canvasFeedback` |
