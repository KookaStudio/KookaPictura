## ADDED Requirements

### Requirement: Production header hook budget

The local fast and full gates and guards CI SHALL run
`scripts/check-fortest-budget.sh`. It SHALL count each literal `ForTest` in
`.h` files below `crates/pictura-app/cpp`, skipping directories named `tests`.
The ceiling in `scripts/fortest-budget.txt` MUST only decrease or stay fixed.

#### Scenario: Only production header matches count

- **WHEN** the production header count is at or below the ceiling
- **THEN** the guard passes even with additional matches in tests or source files

#### Scenario: Header growth exceeds the ceiling

- **WHEN** a header adds a match above the ceiling
- **THEN** the guard fails and reports the count and ceiling

#### Scenario: Invalid or raised ceiling

- **WHEN** the budget is missing, malformed or increased over the base budget
- **THEN** the guard fails

#### Scenario: Base availability

- **WHEN** an explicit comparison base is supplied
- **THEN** the guard rejects an unresolved base but permits a valid base without a budget on first rollout

#### Scenario: Shared gate placement

- **WHEN** local fast, local full and CI guards select checks
- **THEN** each includes the header budget
