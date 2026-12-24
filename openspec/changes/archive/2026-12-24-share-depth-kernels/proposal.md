# Proposal

## Why

Mirrored adjustment kernels in pictura-adjust require the same fixes in two places (#1847). A single implementation makes the depth-specific rounding rules explicit.

## What Changes

- Share pointwise color and tonal calculations between the byte buffer and native stores.
- Keep byte-domain rounding, alpha preservation, native precision and parameter validation intact.
- Exercise fractional inputs and rounding boundaries alongside the unchanged oracle suite.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

None. The existing `imaging/native-depth-adjustments` contract applies unchanged.

## Impact

Only pictura-adjust internals and tests change. Public APIs, file formats and dependencies stay unchanged.
