## Why

Follow-up review of the Preferences UI layout (#1939) found three remaining
problems: Brightness should be a left-aligned number field with step arrows
rather than a slider, Edit > Preferences disappeared on macOS because Qt's
menu-role heuristic relocated the submenu, and the Type text-engine choices
should be independently deselectable.

## What Changes

- General > Brightness becomes a numeric spin box with up/down arrows aligned
  with the other General fields, replacing the slider.
- The explicit menu hierarchy keeps the Preferences submenu under Edit on every
  platform by opting submenu actions out of macOS menu-role relocation.
- The Type > Choose Text Engine Options radio controls toggle independently and
  can each be selected or cleared, so one or both may be off.

## Capabilities

### Modified Capabilities

- `ui/application-shell`: Brightness preference control and Preferences menu
  placement.
- `ui/type-preferences`: independently deselectable text-engine choices.
