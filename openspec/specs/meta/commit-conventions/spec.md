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
