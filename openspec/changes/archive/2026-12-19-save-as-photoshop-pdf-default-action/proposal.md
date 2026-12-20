## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now ships the Photoshop-style image actions, but it still
lacks the `Save as Photoshop PDF` action: a one-step Save action that lets a
user write the active document as a Photoshop PDF through the normal save
dialogs.

## What Changes

- Add `Save as Photoshop PDF` as the tenth action in the compiled-in
  `Default Actions` set, after Quadrant Colors and before Duplicate Layer.
- Give it one enabled `Save` step using `file.saveAs` with dialog replay
  required and the recorded settings As Photoshop PDF, Preset High Quality
  Print, the description "Use these settings to create PDF documents for
  quality printing.", Downsample Size 300 per inch, Downsample Threshold 450
  per inch, Compression Type 7, Registry Name empty, and With Lower Case.
- On playback, open the Save As dialog with the Photoshop PDF filter selected,
  then seed the Save Adobe PDF dialog from the step's preset and settings and
  write the chosen `.pdf` path. Cancelling the save dialog stops playback.
- Update the High Quality Print built-in preset description and registry name to
  match the action's recorded values.
- Show the action's parameter labels in the Actions tree, including the modal
  required state on the Save step.
- Bump the persisted default-actions upgrade revision to 12 so older palettes
  gain the new action once after Quadrant Colors.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Save as Photoshop
  PDF`, the action opens the PDF save dialogs on playback, and older palettes
  gain it at revision 12.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels.

## Impact

`crates/pictura-script` (compiled-in default set and tests),
`crates/pictura-codec` (High Quality Print preset description),
`crates/pictura-app` (PDF save dialog seeding, `file.saveAs` modal/executor
handling, Actions tree parameter display, Qt tests). No PSD/PSB, `.atn`
container, dependency, or documentation changes.
