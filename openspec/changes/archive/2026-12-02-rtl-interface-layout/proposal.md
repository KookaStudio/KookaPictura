# Proposal

## Why

Imported and bundled right-to-left translations currently leave the application in the system's layout direction, which can disagree with the selected interface language and can mirror canvas controls incorrectly.

## What Changes

- Select application layout direction from the successfully installed UI catalog, including bundled and imported RTL catalogs, before constructing the frame; preserve English fallback and self-test determinism.
- Mirror shell menus, toolbox and dock layout while retaining left-to-right canvas coordinates, rulers, scrollbar direction and pointer mapping.
- Keep filenames and numeric measurements legible in mixed-direction labels and preserve the independent system numeric locale.
- Ship bundled Arabic and Hebrew catalogs, offer them in Preferences and system language selection, and set right-to-left layout for both.

## Capabilities

### New Capabilities

- `ui/rtl-interface-layout`: RTL chrome and canvas invariants for the selected UI catalog.

### Modified Capabilities

None.

## Impact

Qt shell localization startup, `translations/pictura_ar.ts`, `translations/pictura_he.ts`, frame and canvas widgets, mixed-direction display sites and Qt tests. No new dependencies or Type-tool text behavior.
