# Proposal

## Why

Changing the interface language currently requires restarting, which interrupts open work. Issue #1501 asks whether existing Qt surfaces can be retranslated safely and for a recommendation grounded in representative evidence.

## What Changes

- Investigate translator replacement, retranslation of existing and newly created UI, and preservation of application state and numeric locale.
- Document a staged recommendation and the risks of switching direction, coordinated with #1488. Any prototype is representative and must not expose incomplete live switching as a supported feature.
- Preserve proposed future acceptance scenarios in `target-scenarios.md` as a non-normative draft. A later shipping change must specify and implement any adopted behavior.

## Capabilities

None. This investigation changes no behavior or capability specs (`skip_specs: true`). The existing `ui/localization` restart and import requirements remain authoritative until a shipping change explicitly modifies them.

## Impact

Investigation spans the Qt shell's translation ownership, Preferences, menus, tool options, panels, dialogs, models and RTL layout. No new dependency is proposed. #1488 owns startup RTL direction and overlaps localization, frame, panel and canvas code.
