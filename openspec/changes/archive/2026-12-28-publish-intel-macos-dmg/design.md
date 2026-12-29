## Context

The `upload` job downloads the `macos` artifact only. The Intel leg keeps
`macos-x86_64`.

## Decisions

- Download `macos-x86_64` with `continue-on-error`, so a failed Intel leg leaves
  the Apple Silicon upload intact and the run still reports the failure.
- Keep the Apple Silicon asset name, which existing installs look for.
- An unrecognised Mac architecture selects no asset, and the updater offers the
  release page.
