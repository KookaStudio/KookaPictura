# Design

## Context

`TypeToolHandler::refreshOverlay()` builds one `ImageView::TypeOverlay`: the
text image, caret, baselines, selection, overflow, placement point, box, and
pivot. Most of those come from the engine's layout, and `registerTypeFont()`
runs first, so the first refresh after a family is chosen pays the font load.
`beginSession()` calls it on press and the box-drag branch of `onMove()` calls it
on every move, so the drag paints only after the load.

## Goals / Non-Goals

**Goals:**

- Paint the placement point on press and the dashed box on every drag move
  without running any font-dependent layout.
- Keep the full preview, caret, and overflow behaviour once the drag settles.

**Non-Goals:**

- Moving the font load off the UI thread.
- Changing when a committed layer or a reopened layer registers its font.

## Decisions

### D1. One overlay refresh, an optional text pass

`refreshOverlay(bool textPreview)` always fills the frame fields (`active`,
`mask`, `pathKind`, `canvas`, `hasPlacement`, `placement`, `box`, `hasPivot`,
`pivot`). Only the `textPreview` pass clears and fills `stops_`, registers the
font, and builds the image, caret, selection, baselines, Ctrl point box, and
overflow. A second frame-only function would duplicate the frame fields.

### D2. Frame-only on press and during the box drag

`beginSession()` uses the frame-only pass for a new point/paragraph session; a
reopened layer and a path hit still take the full pass because their caret and
baselines are needed at once. The `boxDrag_` branch of `onMove()` uses the
frame-only pass, so the dashed rectangle follows the pointer. `onRelease()`
finishes a new box with the full pass, which is where the font loads and the
placeholder preview appears. The frame painted during the drag stays on screen
while that load runs.

The shell's `textEditingChanged` notification is deferred the same way for a
new box. The Character panel answers it by registering the face for its OpenType
feature row, so sending it on press would still load the font before the drag.
A reopened layer and a path hit keep the immediate notification.

Until that notification, `refreshOverlay()` forces the frame-only pass whatever
its caller asked for. That covers the Ctrl box (`setCtrlBox`), an options change,
and a panel edit during the drag. If the release is lost (a popup grabs the
mouse), the next press or key settles the box through `settleBoxDrag()`, which
clears the drag, notifies the shell, and lays the text out.

### D3. Test hooks in the font registry

`type_fonts` gains a load counter and a way to forget one face's "already
handed over" key. The counter moves only when the face bytes are handed to the
engine, so a family that resolves to nothing is not counted. The test forgets
the session's family, resets the counter, presses and drags (including a Ctrl
press), and asserts the box matches the drag with no load; the release then
loads the face and shows the preview. The engine keeps its copy and registering
the same face twice is a no-op there, so forgetting only makes the shell redo
the resolution.

## Risks / Trade-offs

- A click without a drag now shows the placeholder preview on release rather
  than on press. The gap is one press-release pair, and the placement point is
  still immediate.
- The frame-only overlay leaves `stops_` empty, so hit-testing and selection
  are stale during the drag. Neither is consulted until the release, which
  rebuilds them.

## Migration Plan

Change the handler and the font hooks, add the Qt Test case, build, and run
`tst_paragraph_type`. To roll back, revert the source change.
