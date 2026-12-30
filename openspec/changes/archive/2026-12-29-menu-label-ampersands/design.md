## Context

Labels reach a `QAction` from the catalogue, a translation, a user workspace name or a label provider. Some of these escaped `&` and some did not.

## Decisions

- **Escape where the registry writes the text.** The registry has a few writers and many label sources, so a new provider cannot forget to escape. The stored label stays plain, which is what the dialogs and the control socket read.
- **An imported catalog cannot set mnemonics on commands.** An `&` in a translated command name is shown as written.

## Risks / Trade-offs

- Code that compares an action's text with a catalogue label must expect `&&`. Search already reads `&&` as one `&`.
