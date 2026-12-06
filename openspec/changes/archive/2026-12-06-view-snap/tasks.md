# Tasks

## 1. Tests first

- [x] 1.1 Write `tst_view_snap` per the test plan (engine, commands, tools).
- [x] 1.2 Update `tst_rulers_guides` (origin snaps / unsnapped with Snap off, ruler and moved guides snap) and `tst_transform_distort` (Snap off).

## 2. Engine and state

- [x] 2.1 Add `snap.h/.cpp` with `SnapSettings`, `SnapTargets` and `collectSnapTargets`.
- [x] 2.2 Mark the Snap catalogue entries implemented and checkable, drop the Smart Guides shortcut, and regenerate `command_ids.h`.
- [x] 2.3 Add the session fields, View menu handlers and checked providers, and push the settings to ToolController and the rulers.

## 3. Tools

- [x] 3.1 Marquee, slice, slice select, shape and pen.
- [x] 3.2 Crop (replace the private snap).
- [x] 3.3 Move tool with Smart Guides, selection move, Path/Direct Selection.
- [x] 3.4 Free Transform handles and move; gate the Distort snap.
- [x] 3.5 Guide drags, ruler guides and the ruler origin.

## 4. Close-out

- [x] 4.1 Fix `menus.md` (docs commit), update `ROADMAP.md`, `PARITY.md`, the parity-gap register and `STATE.md`; archive the change.
