# Proposal

## Why

Menu greying is wired one command at a time: about 196 of 558 implemented commands have an enablement provider, so the rest stay enabled with no document open or in a mode they cannot handle (#501, UI-002 core, parity gap UI-5). Menu customization shipped separately; this change adds the enablement matrix.

## What Changes

- A declarative enablement matrix covers every catalogue command. It holds requirements over document presence, colour mode, bit depth, selection and layer count, sourced from the CS6 Help where it states them.
- The registry ANDs the matrix with the existing per-command providers and reads the document state once per menu refresh.

## Capabilities

### New Capabilities

- `ui/menu-enablement`: The per-command enablement matrix and how it combines with providers.

### Modified Capabilities

None.

## Impact

The Rust command catalogue gains an enablement table exposed over the cxx bridge, and `CommandRegistry::refresh()` gains an enablement snapshot. No new dependencies.
