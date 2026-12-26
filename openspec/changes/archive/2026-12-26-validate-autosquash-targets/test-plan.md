# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| autosquash_headers | Create a fixup via Git and try all three directives with valid, unnumbered and unknown-type targets. | Only valid targets pass. | `check-commit-msg::autosquash_headers` |
