# Header hook budget

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| Only production header matches count | Add nested test headers and implementation files, then remove all production matches. | At and below budget pass, including zero. | `fortest_budget_test::check_counts` |
| Header growth exceeds the ceiling | Add a second match on the same line. | Exit nonzero with both counts. | `fortest_budget_test::check_counts` |
| Invalid or raised ceiling | Remove, corrupt and raise a base fixture ceiling. | Each attempt fails. | `fortest_budget_test::check_budget` |
| Base availability | Compare to an empty Git tree and a missing ref. | Initial rollout passes and an unresolved explicit base fails. | `fortest_budget_test::check_base` |
| Shared gate placement | Select local fast, local full and CI checks. | All include the guard. | `fortest_budget_test::check_placements` |
