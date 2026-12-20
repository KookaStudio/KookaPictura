# Proposal

## Why

Photographers need a shareable HTML gallery they can open locally or copy to a static web host. The legacy Web Photo Gallery templates are unavailable to Pictura, so the gallery needs independently authored styles.

## What Changes

- Add File ▸ Automate ▸ Web Photo Gallery with explicit Files or Folder sources, a new destination folder and two original styles.
- Export a self-contained gallery with a thumbnail index, a linked detail page for each photo and freshly encoded JPEGs at both sizes.
- Bound source loading, image work and total output. Publish the entire gallery as a unit and report cancellation, refused formats and write failures.

## Capabilities

### New Capabilities

- `interop/web-photo-gallery` — Offline HTML/JPEG photo gallery export and its controls.

### Modified Capabilities

## Impact

Adds an Automate dialog and command catalogue entry plus an app job that uses shared, bounded image loading and existing color and JPEG facilities. Update the public File menu reference and record the scoped coverage in ROADMAP.md and PARITY.md when the command ships. Existing scripting and export commands keep their contracts.
