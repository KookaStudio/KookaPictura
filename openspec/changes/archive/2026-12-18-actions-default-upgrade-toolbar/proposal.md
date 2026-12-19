## Why

After adding `Vignette (selection)` to the compiled-in `Default Actions` set,
two usability bugs remained for existing installations:

- A persisted `Actions Palette.psp` keeps the old four-action default set, so
  the new Vignette action is invisible until Reset Actions is run.
- Selecting a row in the Actions tree does not refresh the toolbar, leaving
  Play (and Record/Delete) grayed out until another panel refresh happens.

## What Changes

- Add a compiled-in default-actions revision to the session state and upgrade a
  loaded `Default Actions` set by inserting any missing compiled-in default
  actions (with `Vignette (selection)` first) and clearing modal dialog replay
  from an existing Vignette action's command steps. Existing actions and order
  are preserved, and the revision is persisted so a later deliberate deletion is
  not undone on the next launch.
- Refresh the Actions toolbar when the tree selection changes.
- Add Rust and Qt regression tests for the palette upgrade and toolbar state.

## Capabilities

### Modified Capabilities

- `document/action-engine`: persisted palettes upgrade the compiled-in default
  actions once.
- `ui/actions-panel`: toolbar enablement follows selection changes immediately.

## Impact

`crates/pictura-script` (library upgrade), `crates/pictura-app` (bridge,
session state, panel toolbar wiring, tests). No document format, dependency, or
documentation changes.
