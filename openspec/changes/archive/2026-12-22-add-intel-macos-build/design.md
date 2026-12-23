## Context

`macos.yml` has one `macos` job on `macos-15` plus an `upload` job that
downloads the `macos` artifact and attaches it to the release. All build steps
live in the `macos-bundle` composite action. Nothing in CMake, Cargo, or the
bundle packaging pins an architecture, so a native build on an Intel runner
needs no source change.

## Decisions

- **A matrix, not a second job.** Both legs run the same steps, and the
  architecture-specific values are in the matrix: the runner, the expected slice,
  the artifact name, and the DMG suffix. A copied job would drift.
- **Native, not universal or cross-built.** Each runner builds its own
  architecture, so the Intel self-test runs on Intel hardware rather than under
  Rosetta or not at all.
- **The arm64 names are unchanged.** The `macos` artifact and
  `KookaPictura-<version>-macOS.dmg` are what `upload` and the release consume,
  so the Intel leg takes the `-x86_64` suffix.
- **Built on every trigger, published on none.** The Intel leg runs for the
  Release PR dry run, release tags, and dispatch, so #705 only has to add the
  upload. `upload` runs when the run is not cancelled, not on success of every
  leg: it downloads only the `macos` artifact, so a missing arm64 DMG still fails
  it, while an Intel failure leaves the arm64 release asset unaffected (the run
  itself still reports the failure).
- **The mounted image is checked, not the build tree.** The composite action
  already checks `minos` on `build/pictura.app`; the workflow repeats the
  check, and adds `lipo -archs`, on the executable inside the mounted DMG,
  because that is the artifact users get.

## Risks

- The `macos-26-intel` label is GitHub-hosted and may be retired. The matrix
  makes the leg one entry to drop or replace.
- The Qt and Rust caches are shared across the legs only where their keys
  already separate the hosts. rust-cache keys on the rustc host. The official
  macOS Qt binaries are universal, so a shared Qt cache is correct for both.
