# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `pr_conventions_event` | Open or reopen an eligible test PR. Edit its title between conventional and non-conventional forms. Synchronize its commits with valid and invalid messages. | Both named checks start on each event and report the appropriate pass or failure. | manual: GitHub delivers the PR events and publishes check results |
| `pr_conventions_base_config` | On an eligible fork test PR, make a benign change that relaxes the commitlint rules in the PR and include a commit the base rules reject. | The checkout uses the base SHA and the commit check rejects the commit under the base rules. | manual: GitHub provides the fork PR API context and event token to the pinned action |

Local validation checks the trigger, activity types, permissions, action pins,
base-commit checkout, and disabled checkout credential persistence.
