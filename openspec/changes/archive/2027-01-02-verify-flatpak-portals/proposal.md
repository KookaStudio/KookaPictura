## Why

The installed bundle already requests Qt portal dialogs, but the release smoke test cannot detect broad home access or a chooser that never exports the selected files (#647).

## What Changes

- Exercise the installed sandbox against a private host fixture in release CI.
- Add a desktop probe for Open and Save As grants and an offscreen Qt regression for the fallback chooser.

## Capabilities

### New Capabilities

- `verification/flatpak-portals` covers the installed bundle and file chooser boundaries.

### Modified Capabilities

None.

## Impact

Flatpak workflow, Python tooling, Qt Test, packaging guidance and tracking. No application permission or dependency changes.
