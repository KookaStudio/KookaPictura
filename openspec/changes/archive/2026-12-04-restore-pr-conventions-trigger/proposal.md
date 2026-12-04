## Why

GitHub's default public-repository event policy blocks the current trigger
before either PR conventions job starts. Restore title and commit validation on
public pull requests, including eligible pull requests from forks.

## What Changes

- Trigger the existing title and commit checks on ordinary pull request events.
- Load commitlint configuration from the exact base revision.
- Preserve the activity types, job names, lint rules, and read-only permissions.

## Capabilities

### Modified Capabilities

- `meta/commit-conventions`

## Impact

`.github/workflows/pr-conventions.yml` and the commit conventions contract.
