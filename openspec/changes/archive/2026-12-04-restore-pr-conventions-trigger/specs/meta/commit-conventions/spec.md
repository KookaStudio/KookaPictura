## ADDED Requirements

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
