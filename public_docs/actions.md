# Actions

An **action** is a saved sequence of editing steps that you can play back on a
document. Instead of repeating the same menu commands and settings by hand, you
record them once and run them again whenever you need them. Actions can apply
adjustments, create layers, fill selections, run filters, add text, save files
and perform many other operations.

Actions are grouped into **action sets**. Kooka Pictura ships a built-in set
called **Default Actions**, and you can create your own sets for your own
workflows.

## Open the Actions panel

Choose **Window ▸ Panels ▸ Actions** or press `F9`.

The panel shows a tree with three levels:

- **Action set** — a named group of actions.
- **Action** — one recorded sequence.
- **Step** — one command inside the action.

Each row has two small columns before its name:

- The **check mark** includes or excludes the step. Click it to skip a step
  without deleting it.
- The **dialog icon** is the **modal control**. When it is on, playback pauses at
  that step so you can enter values or use the tool.

Click the triangle beside a set, action or step to expand it. Expanding a step
shows the settings that were recorded with it.

At the bottom of the panel are buttons for **Stop**, **Record**, **Play**,
**Create New Set**, **Create New Action** and **Delete**. The panel menu also
holds all the commands described below.

## Built-in Default Actions

The **Default Actions** set is built in and is always available from **Reset
Actions**. It contains:

| Action | What it does |
|---|---|
| Vignette (selection) | Uses the active selection: feathers it, copies it to its own layer, isolates it, and places a white layer beneath the copy. |
| Frame Channel - 50 pixel | Builds a 50-pixel photo-edge frame using selections and channels. Stops with a message if the image is smaller than 100 pixels wide or tall. |
| Wood Frame - 50 pixel | Runs Frame Channel, then builds a wood-textured frame with noise, motion blur and bevel styles. |
| Cast Shadow (type) | Rasterizes a type layer, duplicates it as a shadow, flips and fills it gray, blurs it and sets it to Multiply at 75% opacity. |
| Water Reflection (type) | Rasterizes a type layer, duplicates it as a reflection, flips it, adds Ripple and Motion Blur, reduces saturation and sets 65% opacity. |
| Custom RGB to Grayscale | Uses a monochrome Channel Mixer and converts the document to grayscale. |
| Molten Lead | Builds a metallic texture with clouds, find edges, levels, curves, invert, plaster and unsharp mask. |
| Sepia Toning (layer) | Merges visible layers into a copy, desaturates it and adds a clipped, colorized Hue/Saturation adjustment layer. |
| Quadrant Colors | Desaturates a layer copy, adjusts levels and curves, then applies a different Color Balance to each quadrant. |
| Save as Photoshop PDF | Opens Save As with Photoshop PDF selected and the High Quality Print preset, then saves the chosen path. |
| Gradient Map | Takes a snapshot, switches to RGB, adds a Gradient Map adjustment layer with the Blue, Red, Yellow gradient at 70% Opacity and Overlay blend mode. |
| Duplicate Layer | Duplicates the current layer. |
| Flatten Image | Flattens all layers into one. |
| Grayscale | Converts the document to grayscale mode. |
| Resize to 1000 px | Resizes the image to 1000 pixels wide, keeping proportions, with Bicubic resampling. |

You can play these actions directly, copy and edit them, or use them as a
starting point for your own actions. Some actions expect a particular kind of
document or layer (for example, Cast Shadow and Water Reflection are designed
for type layers, and Vignette needs a selection).

## Recording an action

1. Open or create the document you want to work on.
2. If you want a new set, click **Create New Set** or choose **New Set…** from
   the panel menu and give it a name.
3. Select an action set, an action, or a step. Click **Create New Action** or
   choose **New Action…** from the panel menu.
4. Enter an action **Name**, choose its **Set**, and optionally assign a
   **Function Key** (`F1`–`F12` with optional `Shift` and `Ctrl`) and a
   **Color**. Leave **Record** checked to start recording immediately, then
   click OK.
5. Click **Record** (or choose **Start Recording** from the panel menu). The
   panel shows that recording is active.
6. Perform the steps you want to save. Each recordable command is appended to
   the selected action in order.
7. Click **Stop** (or choose **Stop Recording**, or press `Esc`) to finish.

To add more steps later, select an action (to append) or a step (to insert
after it) and start recording again.

### What gets recorded

While recording is on, Kooka Pictura records:

- Menu commands that have a recorded command implementation, including
  adjustments, fills, selections, transforms, mode changes, snapshots, layer
  creation and layer property edits, type actions, filters, and save steps.
- The values you confirm in dialogs. Those values are stored with the step and
  reused on playback.
- **Allow Tool Recording** strokes and toolbar tools when the option is on (it
  is on by default):
  - Completed Brush, Pencil, Color Replacement, Mixer Brush, Clone Stamp,
    Pattern Stamp, History Brush, Art History Brush, Eraser, Background Eraser,
    Blur, Sharpen, Smudge, Dodge, Burn and Sponge strokes become one tool-stroke
    step each.
  - Gradient, Paint Bucket, Magic Eraser, Move, marquee, lasso, Magic Wand,
    Quick Selection, Perspective Crop, Spot Healing Brush, Healing Brush, Patch,
    Content-Aware Move and Red Eye record as one command step each.

Mask strokes and native tool-specific strokes are refused with a message rather
than recorded partially. Turn **Allow Tool Recording** off in the panel menu if
you do not want tool strokes in your actions.

Commands that are not recordable are not added while recording. Use **Insert
Menu Item…** to add one explicitly.

### Things to watch for

- The recorded values are the values in effect at record time: the active layer,
  the foreground color, the document mode, dialog settings, and so on.
- Recorded file paths are replayed as recorded. Prefer saving to a folder or
  changing the path when you play the action.
- Position-based commands use the current ruler units. If an action will run on
  documents of different sizes, use percentage ruler units while recording.
- Recording and playback cannot run at the same time.

## Inserting special steps

Use the panel menu to add steps that are not ordinary recorded commands:

- **Insert Stop…** pauses playback and shows a message. Tick **Allow Continue**
  to let the user continue after reading it.
- **Insert Menu Item…** inserts a command by choosing it from a list. The
  command runs at playback and opens its dialog when it has one, but its
  settings are not recorded.
- **Insert Path** inserts the currently selected path. On playback the action
  sets the work path to that path. A later Insert Path replaces an earlier one
  unless you record a Save Path step between them.
- **Insert Conditional…** is a Kooka Pictura extension. It chooses a **Then**
  action or an **Else** action based on whether the current document is square,
  has a particular color mode, or has a selection. Both actions must come from
  the same set, and at least one branch must be chosen.

## Playing actions

Select a set, an action or a step and click **Play**, choose **Play** from the
panel menu, or press the action's function key if it has one.

- Playing a **set** plays its included actions in order.
- Playing an **action** plays its included steps in order.
- Playing a **step** starts from that step to the end of the action.
- `Ctrl`/`Cmd`-click **Play** or `Ctrl`/`Cmd`-double-click a step plays only that
  step.

Unchecked (excluded) steps are skipped. Only one playback runs at a time, and
recording is unavailable while playback is running.

### Playback options

Choose **Playback Options…** from the panel menu to set the speed:

- **Accelerated** (default) runs at normal speed; the screen may not update
  between steps.
- **Step By Step** redraws the document after each command.
- **Pause For __ Seconds** waits a set time between commands.

### Modal controls and dialog options

The dialog-box icon beside a step, action or set controls whether playback
pauses there. A red icon means only some of the commands in that action or set
are modal.

Click the icon to toggle it for a step, an action or a set. Each step also
stores dialog options:

| Dialog options | What it means |
|---|---|
| Optional | The modal icon controls whether the dialog opens. |
| Required | The dialog always opens and the modal icon cannot be turned off. |
| None | The dialog never opens and the modal icon cannot be turned on. |
| Specific | Used by Insert Menu Item: the icon stays off, but the command's dialog still opens on playback. |

Modal controls cannot be changed in Button mode.

### Undoing an action

Playback does not create a single undo entry for the whole action. Each command
records its normal history state. To undo a complete action, take a snapshot in
the **History** panel before playing it, then click the snapshot in History to
return to the state before playback.

If a step fails, playback stops and reports the error. Cancelling playback
leaves steps that already ran applied.

### Button mode

Choose **Button Mode** from the panel menu to show each action as a button
instead of the tree. Clicking a button plays the whole action; excluded steps
are still skipped. You cannot view steps, change modal controls or edit
exclusions in Button mode. Choose **Button Mode** again to return to the tree.

## Editing and managing actions

- **Change a step's settings:** double-click the command step to open it and
  overwrite its recorded values.
- **Rename a set or action:** double-click its name, or use **Set Options…** or
  **Action Options…**.
- **Change options:** **Action Options…** edits the action's name, target set,
  function key and color. **Set Options…** renames the set.
- **Reorder:** drag steps within an action or to another action; drag actions
  within a set or to another set.
- **Duplicate:** choose **Duplicate** from the panel menu, `Alt`/`Option`-drag,
  or drag an item onto the Create New Action or Create New Set button.
- **Delete:** select an item and click the Delete button or choose **Delete**.
- **Record Again…** re-runs the selected action with prompts so you can capture
  new dialog values.

### Function keys

An action can have a function key from `F1` to `F12`, with optional `Shift` and
`Ctrl`/`Cmd` modifiers. Pressing the key plays the action. If the key collides
with a command shortcut, the action takes priority and the dialog warns you. A
key already assigned to another action cannot be assigned again. Clearing the
key or deleting the action restores the command's shortcut.

On Windows, `F1`, `Ctrl+F4` and `Ctrl+F6` are reserved and cannot be assigned.

## Droplets

A **droplet** is a file that runs one action on the images and folders you give
it, without opening the main window. It holds its own copy of the action, so
later edits to the action do not change it. Create the droplet again to update
it.

1. Select the action and choose **File ▸ Automate ▸ Create Droplet…**.
2. Under **Save Droplet In**, click **Choose…** to pick the `.opd` file.
3. Set the same options as in **Batch**: overrides, destination, file naming and
   error handling. With the destination **None**, the action must contain a Save
   or Save As step. Save writes over the file being processed. Save As writes to
   the folder and format you recorded, under each file's own name.
4. On Linux, tick **Also create desktop launcher** to get a `.desktop` file next
   to the droplet. Flatpak and Snap versions do not offer it.
5. Click OK.

**Save and Close** replaces your original files. Choose **Folder** to keep them.

To run a droplet, drop files or folders on its launcher. Some file managers ask
you to allow the launcher first, and some do not accept drops on launchers. You
can always use a terminal:

```bash
pictura --droplet "Resize.opd" photo.jpg holiday-photos/
```

A progress window appears while the files are processed. Add `--headless` to run
without any window, for example in a script. The exit status is 0 when every file
was processed, 1 when a file failed or you cancelled, and 2 when the droplet
could not start.

The launcher stops working if you move the droplet or Kooka Pictura.

## Saving, loading and resetting sets

- **Save Actions…** saves the selected set as a `.atn` file (one set per file).
  Hold `Ctrl+Alt` (`Cmd+Option` on macOS) while saving to write a readable text
  listing instead; the text listing cannot be loaded back.
- **Load Actions…** adds the sets from a `.atn` file to the library without
  removing existing sets.
- **Replace Actions…** replaces the entire library with the file's sets. Save a
  copy first if you might want your current actions back.
- **Reset Actions** restores the built-in **Default Actions** set. Choose
  **Reset** to replace the library or **Append** to add the default set under a
  new name.
- **Clear All Actions** empties the library.

Placing an `.atn` file in `Presets/Actions` makes its set appear at the bottom
of the Actions panel menu after you restart Kooka Pictura.

Your library is saved automatically between sessions in the application state
directory, so actions you record or edit are still there next time you open the
application.
