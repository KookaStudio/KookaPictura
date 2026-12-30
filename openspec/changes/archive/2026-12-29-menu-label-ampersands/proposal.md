## Why

Nine menu commands have an `&` in their name, and the menus show an underlined character in its place: `Units & Rulers` reads "Units _Rulers" (#2056). Qt reads a single `&` in an action's text as a mnemonic marker.

## What Changes

- The command registry escapes every label when it writes it to a menu or an action.
- Labels are plain text everywhere else: in the catalogue, in translations, in user labels and in label providers. The three places that escaped a label themselves no longer do.
- Panel menus that build their own entries, and the workspace switcher, escape their text with the same helper.

## Capabilities

### New Capabilities

- `ui/menu-command-labels`: how a command's name appears in menus and in the places that list commands.

### Modified Capabilities

None.

## Impact

`commands.cpp`, the New Window For label provider, the Layers and Properties panel menus, and the options bar. Command menus lose nothing: no catalogue label or bundled translation uses `&` as a mnemonic.
