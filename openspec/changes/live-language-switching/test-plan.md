# Test plan

This investigation has no behavioral spec scenarios (`skip_specs: true`) and does not implement live switching. The checks below assess the investigation deliverables; future implementation tests belong in the shipping change.

| Check | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Surface inventory | Review the cited source paths for existing, lazy and model-backed surfaces and translator ownership. | Findings and their limits support the recommendation. | manual: assessing the completeness and interpretation of source evidence requires reviewer judgment |
| Direction coordination | Review the recorded agreement with the #1488 owner and its layout and serialization boundary. | Ownership, unresolved questions and dependency are clear. | manual: coordination and agreement require human review |
| Contract and follow-up | Compare the draft scenarios with the existing localization restart and import requirements and the recorded follow-up. | Draft is non-normative, current requirements remain authoritative, and future shipping work is identified. | manual: evaluating the proposed scope and contract relationship requires reviewer judgment |
