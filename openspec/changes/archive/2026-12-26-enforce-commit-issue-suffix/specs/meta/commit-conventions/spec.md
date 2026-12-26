## ADDED Requirements

### Requirement: Commit subjects carry an issue number

Local and PR commit validation SHALL require a description followed by a space
and a positive decimal GitHub issue number in parentheses prefixed with #.
Only the optional trailing ` TASK-ALLOWS-DOCS` marker MAY follow the suffix.
Merge commits and release-please's `chore(master): release X.Y.Z` headers
SHALL remain accepted without issue numbers.

#### Scenario: Allowed headers [allowed_headers]

- **WHEN** a contributor uses a listed type with a numbered issue suffix, optionally followed by the docs marker
- **THEN** commitlint accepts the header

#### Scenario: Missing issue or invalid type [invalid_headers]

- **WHEN** a commit omits the suffix, puts it in the body, uses a malformed number or uses an unknown type
- **THEN** the commit fails validation

#### Scenario: Automated headers [automation_headers]

- **WHEN** the message is a merge or release-please version header
- **THEN** validation accepts it without exempting ordinary chores

### Requirement: Tracked commit hook runs the local CLI

An executable `.githooks/commit-msg` SHALL validate Git's message file using
the worktree's locked development-only commitlint installation. The hook SHALL
block invalid commits and explain how to install missing dependencies.

#### Scenario: Git invokes the hook [git_hook]

- **WHEN** an opted-in checkout attempts invalid and valid commits
- **THEN** only the valid commit lands

#### Scenario: Installation missing [missing_install]

- **WHEN** a checkout lacks the local CLI
- **THEN** the hook fails with npm ci instructions
