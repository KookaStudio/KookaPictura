# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Every editable kind retains its controls | Compare each editor page with fixed expectations for every kind, mode and version in the fixture matrix. | Ordered metadata, initial values, defaults and dedicated controls match. | `pictura-render::schema_covers_every_editable_adjustment` |
| Edits address the requested parameter | Edit one field at a time, including clamped values, then inspect the decoded block and unrelated data. | Each field targets its own channel or descriptor item and preserves unrelated data. | `pictura-render::schema_edits_address_each_field` |
| Invalid edits leave the source intact | Try an unavailable field and cross Levels input black past white. | Both fail and the source bytes survive. | `pictura-render::schema_rejects_invalid_edits` |
| Dedicated operations retain their semantics | Switch legacy and monochrome modes, select a preset, edit curves and reset Hue/Saturation. | Decoding yields the expected modes, preset, points and neutral values. | `pictura-render::schema_preserves_special_operations` |
