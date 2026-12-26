# meta/commit-conventions Specification

## Purpose
Defines the CI contract that pull request titles and commits use the
Conventional Commits format that release-please consumes, so a malformed
message cannot silently disappear from the changelog.

## Requirements

### Requirement: PR titles are validated on every pull request

The repository SHALL run a check on every pull request that validates the title
against Conventional Commits using the repository type list, because
squash-only merging makes the PR title the commit message on `master` that
release-please parses. The check SHALL be configured as a required status check
on `master` so a non-conventional title cannot be merged.

#### Scenario: A conventional title passes

- **WHEN** a pull request title is `fix(codec): RLE row padding (#12)`
- **THEN** the title check passes

#### Scenario: A non-conventional title fails

- **WHEN** a pull request title is `fixed the thing`
- **THEN** the title check fails

#### Scenario: A title edit is re-validated

- **WHEN** the title of an open pull request is edited
- **THEN** the title check runs again against the new title

### Requirement: The allowed types match the repository convention

The accepted types SHALL be `feat`, `fix`, `docs`, `style`, `refactor`, `perf`,
`test`, `build`, `ci`, `chore`, and `revert`, declared in the repository in
`commitlint.config.mjs`, and validation SHALL reject `bug` and every type
outside the list.

#### Scenario: An unknown type fails

- **WHEN** a title or commit uses a type such as `bug`
- **THEN** validation fails

### Requirement: Every commit in a pull request is validated

The repository SHALL validate every commit in a pull request against the same
Conventional Commits rules and type list, so the check reports non-conventional
commit messages before a branch lands, even though squash-only merging keeps
those commits off `master`.

#### Scenario: A malformed commit fails

- **WHEN** a pull request contains a commit whose header is not a Conventional
  Commit
- **THEN** the commit check fails

#### Scenario: Merge commits are ignored

- **WHEN** a pull request branch contains a `Merge branch ...` commit
- **THEN** the commit check does not fail on that commit

### Requirement: PR conventions use the public pull request event

The workflow SHALL use the `pull_request` event for opened, reopened, edited,
and synchronized pull requests. The existing title and commit validation jobs
SHALL use only read permissions. The commit validator SHALL load its
configuration from the exact pull request base revision and SHALL disable
checkout credential persistence.

#### Scenario: An eligible public pull request starts validation [pr_conventions_event]

- **WHEN** an eligible public pull request is opened, reopened, edited, or synchronized
- **THEN** GitHub starts the Conventional PR title and Conventional commits jobs
  with read-only permissions and reports the validation results

#### Scenario: A fork PR uses the target lint configuration [pr_conventions_base_config]

- **WHEN** a pull request from a fork changes the commitlint configuration and is eligible for a workflow run
- **THEN** the commit job reads the configuration from the event's base SHA
  and validates the fork PR commit messages with those rules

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

### Requirement: Autosquash commits validate their targets

Local and PR commit validation SHALL accept Git's `fixup! `, `squash! ` and
`amend! ` prefixes while enforcing the conventional type and issue suffix
on the target subject.

#### Scenario: Autosquash target validation [autosquash_headers]

- **WHEN** a contributor prefixes a conventional numbered header or an invalid target with an autosquash directive
- **THEN** the numbered target passes and targets with an unknown type or missing issue fail
