## Why

The Actions panel showed three columns of check-like glyphs because the two
state columns painted both a native check indicator and a custom icon, making
the controls hard to read. Recording a custom action also captured only filters
and other commands that explicitly reported steps: ordinary menu commands such
as New Layer, Brush/Pencil strokes, and Crop tool commits were not recorded, so
custom actions could not reproduce the UI work the user performed.

## What Changes

- Paint one custom icon per inclusion and modal cell (no native check indicator)
  and keep mouse clicks on those icons toggling inclusion/modal state.
- Automatically record recordable catalogue commands executed through the
  command bus when their handler did not report its own step, skipping a command
  whose modal dialog was cancelled and leaving asynchronous commands to report
  on completion.
- Record New Layer / New Group dialog values and panel layer create, duplicate,
  delete, group, and ungroup actions; add replay executors for those layer
  commands.
- Record Crop tool commits as `image.crop` with rectangle, delete-pixels, fill,
  label, straighten, and resample options, and add its replay executor.
- Default Allow Tool Recording on and migrate sessions that saved the old
  off-by-default value once, so Brush/Pencil strokes record out of the box.

## Capabilities

### Modified Capabilities

- `ui/actions-panel`: icon columns render one glyph each; Allow Tool Recording
  defaults on and migrates the old default.
- `document/action-engine`: command-bus recording covers UI commands, New Layer
  options, Crop tool commits, and default-on tool strokes.

## Impact

`crates/pictura-app` (actions tree view/delegate, command registry, layer panel,
crop tool, image menu executors, session state, tests), `crates/pictura-app`'s
Rust bridge (`command_is_recordable`), and OpenSpec capabilities. No document
format, dependency, or `.atn` container change.
