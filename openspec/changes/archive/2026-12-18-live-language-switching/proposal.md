# Proposal

## Why

Changing the interface language currently requires restarting, which interrupts open work. Issue #1501 asks for live retranslation without losing documents, layouts, or the system numeric locale.

## What Changes

- Prepare and validate a catalog before publishing it, then replace the active translator transactionally with rollback on failure and one `LanguageChange` notification. Treat source English as a valid no-translator candidate and keep the existing imported-catalog validation.
- Retranslate existing and newly constructed menus, commands, shortcuts, dynamic menus, Options bar controls, docked and floating panels, Preferences, file dialogs and models in place while preserving IDs, bindings, values, selection, and user-authored text.
- Apply interface language selection immediately after a confirmed preferences save instead of showing a restart requirement. A failed preparation or save retains the active language and saved choice.
- Apply the catalog's layout direction on live switches while keeping canvas-space interaction and logical panel layout unchanged, coordinated with #1488's RTL rules.
- Keep the system numeric locale independent of the selected UI language.

## Capabilities

### Modified Capabilities

- `ui/localization`: live language selection, transactional publication and failure retention replace the restart contract; live direction transitions follow the installed catalog.

## Impact

The Qt shell's localization runtime, Preferences, menus and command registry, Options bar, docked and floating panels, dialogs, models, and RTL direction handling are affected. Command identities, shortcuts, persisted layouts, document content, and numeric formatting stay unchanged.
