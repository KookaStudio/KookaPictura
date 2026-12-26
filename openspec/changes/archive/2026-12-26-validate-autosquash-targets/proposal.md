## Why

PR #2027 review found that disabling broad commitlint exemptions for #69
also prevents Git from creating fixups for valid commits. The new npm
installation also removes optional oracle packages in root node_modules.

## What Changes

- Parse Git autosquash prefixes in local and PR checks.
- Document an isolated install of the optional ag-psd oracle.

## Capabilities

### Modified Capabilities

- `meta/commit-conventions` covers autosquash targets.

## Impact

No changes to CI jobs, dependencies, or Git settings.
