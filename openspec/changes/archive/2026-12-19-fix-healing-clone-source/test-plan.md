# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| [healing_slot_documents] | Sample two distinct donors into separate slots using the two tools, heal a third document, close one donor, then reuse the other slot. | Each repair gets the texture of the selected slot. The live slot still works after the other donor closes. | tst_healing_options::sourceSlotsKeepTheirDocuments |
| [healing_donor_transform] | Apply sampled HealStroke with a separate donor and an asymmetric bright point using identity, flip, rotation, and combined scaling, rotation and flip. | The bright point follows the expected transformed coordinates in each repair. | pictura-paint::healing_transforms_explicit_donor |
