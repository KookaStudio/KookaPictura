## Why

Recording an action that creates a type layer with the Type tool, edits text
through the options bar, Character, Paragraph, Properties, or Styles panels, or
runs Type-menu actions did not append steps to the action. Playing such an
action could not recreate the text layer or apply the text edits.

## What Changes

- Record new point, paragraph, path, and mask type created with the Type tools
  as app-native steps carrying the complete type settings (text, font,
  placement, character, paragraph, and mask mode).
- Record edits to an existing type layer from the Type tool options bar, the
  Character and Paragraph panels, the Layers row type menu, and the Character
  and Paragraph Styles panels as app-native steps carrying the complete type
  settings.
- Record Type-menu commands, Dynamic Text, Warp Text, Load Default Type Styles,
  Find And Replace Text, and type style operations with their parameters, and
  replay them through the type bridge.
- Mark preference and browser type commands non-recordable so they do not add
  empty steps to an action.

## Capabilities

### Modified Capabilities

- `document/action-engine`: type layer creation, text edits, Type menu commands,
  Dynamic Text, Warp Text, Find And Replace Text, and type style operations
  record and replay.

## Impact

`crates/pictura-app` (type tool and panel recording, type action helpers,
Type-menu executors, command registry async exclusions, Qt regression tests),
`crates/pictura-script` (app-native type command classification), and the
action-engine spec. No document format or dependency change.
