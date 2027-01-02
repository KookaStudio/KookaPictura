## Why

#1793 removes the picker’s precision ceiling and keeps the selected white point available after reopening a merge.

## What Changes

- Accept native 16-bit PNG and TIFF and float TIFF exposures in mixed brackets.
- Carry preview EV into document display settings and preserve float RGB TIFF data for reopening.
- Adobe preset interchange remains outside this change.

## Capabilities

### Modified Capabilities

- `imaging/hdr-merge` changes the source depth contract and preview persistence.

## Impact

The CPU merger, Qt decoder, TIFF output and Merge To HDR Pro bridge change. No new dependency.
