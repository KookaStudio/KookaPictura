# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `content_admitted` | Decode binary adjustments (Invert, curv, hue2 and grdm), every supported descriptor key, compact SoCo and vector fills through compatibility and admitted entry points. Include pre-parsed objects where applicable. | Each value matches the expected parameters in both modes. | `pictura-codec::admitted_layer_content_matches_compatibility` |
| `content_absent` | Pass an unknown key under a zero budget, then a short vector header, invalid clrL version and truncated descriptor with ample budget. | Both modes yield absence without a resource error. | `pictura-codec::invalid_layer_content_stays_optional` |
| `content_refused` | Limit a raw descriptor allocation or a dense curve trailer allocation after admitting its legacy curve and then exhaust the cumulative budget on a parsed pattern string (including vector fills), optional gradient opacity stops, vector growth or lookup points. | Each refusal propagates immediately as a typed budget error. | `pictura-codec::layer_content_refusal_propagates`, `pictura-codec::valid_cube_budget_failure_does_not_become_a_missing_lookup`, `pictura-codec::growing_content_vectors_admit_replacement_while_old_storage_is_live` |
