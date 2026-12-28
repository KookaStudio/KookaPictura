## Context

`BatchRunner` sequences open, play, save, and close through the frame and the
Actions panel. Command steps dispatch through the C++ command registry, so a
droplet cannot run in a Qt-free engine; "headless" here means the offscreen
platform, as it does for `--headless --self-test`.

## Decisions

### D1. The embedded action is JSON

`DropletSpec` holds `format`, `version`, `name`, `options` (the Batch
`BatchOptions` model, which names the set and action), and `actions` (an
`ActionSet`). The action model gains serde derives. The file stays diffable, as
`droplets.md` asks, where embedded `.atn` bytes would not. The imported Adobe
descriptor form is not written: it only matters for re-exporting `.atn` files
byte for byte. A checked-in fixture pins the format, because the field names now
come from Rust types.

Only the chosen action and those it reaches through Play and Conditional steps
are embedded. Function keys are dropped so they cannot shadow a shortcut.

### D2. A droplet runs in its own process with a read-only profile

The run replaces the in-process action library with the embedded set. The app
saves that library to the user's palette on quit, so an ordinary profile would
lose the user's actions. `setProfileReadOnly(true)` makes `saveSession`,
`savePreferences`, and `saveLibrary` do nothing. Colour settings and remembered
save options are still read, so output matches a Batch run.

*Alternative:* a temporary copy of the profile. Rejected: fonts, presets, and
colour profiles live there too, and copying them for each run is slow.

### D3. Progress window by default, `--headless` for scripts

The main window is never shown. A normal run shows the Batch progress dialog and
error messages. A headless run prints to stderr. Exit status: 0 when every input
was processed, 1 when an input failed or the run was cancelled, 2 when the
droplet could not start.

A headless run cannot answer a dialog. `ControlScope` already cancels dialogs
for control requests; the runner holds one per input and fails the input when
something was cancelled.

### D4. Destination None needs a save step

Batch leaves documents open for None. A droplet process exits, so the work would
be lost. Creating or running a None droplet is refused unless the action reaches
an enabled `file.save` or `file.saveAs` step.

### D4a. Recorded save paths follow the input

A recorded Save or Save As holds the path that was open or chosen while
recording. Replaying it as recorded would write every input over that one file.
In a droplet, Save writes the active document's own file, and Save As without
the override keeps the recorded folder and format but uses the input's name.
Batch and ordinary playback are unchanged.

### D5. Save and Close matches Batch

`droplets.md` criterion 5 says files are not saved when the action has no Save
As step. Batch saves over the original, and the same document says the droplet
engine is the Batch engine. Droplets follow Batch; the gap register records the
divergence.

### D6. Launcher

The `.desktop` file sits beside the `.opd`, is executable, and quotes `Exec`
arguments by the Desktop Entry rules. It names the AppImage when running from
one. Flatpak and Snap builds do not offer it: files dropped on a host launcher
are outside the sandbox, and the portal path of the saved `.opd` is not a host
path.

## Risks / Trade-offs

- The launcher holds absolute paths, so moving the `.opd` or the app breaks it.
- File managers differ in accepting drops on `.desktop` files; the command line
  is the documented fallback.

## Deferred

`--create-droplet` and a separate wrapper program.
