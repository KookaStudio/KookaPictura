## Why

`File > Automate > Create Droplet…` is a stub (#617). CS6 saves an action plus
its Batch options as a small program that files are dropped on. The Batch engine
(#618) already runs actions over files; what is missing is a portable
descriptor, a way to run it, and the dialog that creates it
(`docs/09-automation/droplets.md`, AUTO-002).

## What Changes

- Add the `.opd` droplet: versioned JSON holding the chosen action, the actions
  it plays, and the Batch options.
- Add `pictura --droplet <file.opd> <files or folders…>`, which runs the droplet
  through the Batch runner in its own process and exits. `--headless` makes the
  run silent, for scripts and CI.
- Implement `File > Automate > Create Droplet…`, sharing the Batch options
  widget, with an optional `.desktop` launcher on Linux.
- Run droplets with a read-only profile, so a run never replaces the user's
  Actions palette, session, or preferences.

## Capabilities

### New Capabilities

- `document/droplets`: the `.opd` format, its validation, the command-line run,
  and the launcher entry.
- `ui/create-droplet-dialog`: the menu command and dialog.

## Impact

- `crates/pictura-script`: new `droplet` module; serde derives on the action
  model; `batch::resolve_inputs`.
- `crates/pictura-app`: actions-engine bridge, `BatchRunner`, `BatchHost`,
  `BatchOptionsWidget`, the new dialog, `main.cpp`, and the session store.
- Trackers: `PARITY.md`, `ROADMAP.md`, `public_docs/`, and the gap register.
- No new dependency.
