# Proposal

## Why

People printing copies of one or more photographs need to fit standard and custom print sizes on one page. Picture Package needs native layouts with a documented, portable format so users can save and share their own arrangements.

## What Changes

- Enable File ▸ Automate ▸ Picture Package with file and folder sources, repeatable built-in layouts and a rectangle editor with native layout import and export.
- Create printable documents with physical page geometry, resolution, color mode, optional labels and a choice of editable layers or a flattened page.
- Reuse the Contact Sheet page-building and publication paths where they are shared, with explicit admission for sources and retained pages.

## Capabilities

### New Capabilities

- `document/picture-package` — Picture Package generation and the Pictura-native layout format.

### Modified Capabilities

## Impact

Adds a Qt dialog, native layout validation and generator wiring. Integrates with the app's non-destructive document lifecycle, memory admission and printing through the standard document commands. Update the public File menu reference with the format and record scoped coverage in ROADMAP.md and PARITY.md when the command ships.
