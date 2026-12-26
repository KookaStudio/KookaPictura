## Why

Issue #69 asks for immediate feedback when a commit omits its issue number.
The PR job already checks types, but a missing issue suffix passes today.

## What Changes

- Apply the issue suffix rule to local commits and the existing PR range validator.
- Provide an executable Git hook and lock development-only npm dependencies.
- Document setup in each worktree and test the hook in an isolated repository.

## Capabilities

### Modified Capabilities

- `meta/commit-conventions` adds local checks and a shared issue suffix rule.

## Impact

Developers who enabled the tracked hooks need to install the tools in each
worktree. Application builds, packaging and PR event permissions stay unchanged.
