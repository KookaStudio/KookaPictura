# Proposal

## Why

The Windows release build for #1367 stops at Debug Toolset's unconditional `unistd.h` include. The same file calls POSIX APIs for Linux metrics, and the Qt suite uses them to construct test data.

## What Changes

- Confine Linux metric collection and system calls to the Linux collector. Keep fixture parsing independent of the host.
- Keep Pictura Metrics available across platforms. Mark Linux-only readings unavailable outside Linux while continuing to show portable application diagnostics.
- Exercise the existing Windows release workflow to verify the MSVC shell and packaged binaries after the fix merges.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/debug-toolset` defines how live Linux readings and portable diagnostics appear across platforms.

## Impact

The change touches the Qt Debug Toolset collector, panel and existing Qt Test suite. The Windows release workflow, packaging inputs and dependency set stay as configured.
