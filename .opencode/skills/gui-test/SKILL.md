---
name: gui-test
description: Run a full GUI test of a feature in the real Pictura app. A temporary walkthrough suite drives the real main window under Xvfb (xcb) with real mouse and keyboard events, saves a screenshot after every step, and reports each check; the agent then reads every screenshot. Use when the user asks for a "full GUI test", a "GUI walkthrough", to "make sure every feature works in the app", or to screenshot a feature working.
license: MIT
compatibility: Linux, run from the repository root, with a configured build/ (cmake -S . -B build -G Ninja).
metadata:
  author: KookaPictura
  version: "1.0"
---

# GUI test

A full GUI test means the real `PicturaMainWindow`, real widgets, and real
input events: clicks on menus and buttons, keys into fields and the canvas,
drags on the canvas. Each step ends in a screenshot that you look at. The Qt
Test suites check state offscreen; this checks what a user sees.

Input: the feature(s) to test. If none are named, use the OpenSpec change on
the current branch (its `spec.md` scenarios and `test-plan.md` manual rows).

## 0. System packages

| Need | Fedora | Debian/Ubuntu |
|---|---|---|
| Virtual X server and `xvfb-run` | `xorg-x11-server-Xvfb` | `xvfb` |
| `xauth`, which `xvfb-run` calls | `xorg-x11-xauth` | `xauth` |
| Qt 6 xcb platform plugin | `qt6-qtbase-gui` | `qt6-base-dev` (or `libqt6gui6`) |
| `libxcb-cursor`, which the xcb plugin needs since Qt 6.5 | `xcb-util-cursor` | `libxcb-cursor0` |
| Mesa GL/DRI for the X server | `mesa-dri-drivers` | `libgl1-mesa-dri` |
| Optional: contact sheets of the shots (`magick montage`) | `ImageMagick` | `imagemagick` |

```bash
sudo dnf install xorg-x11-server-Xvfb xorg-x11-xauth xcb-util-cursor mesa-dri-drivers ImageMagick
```

`scripts/install-deps-fedora.sh` already installs Qt, Mesa, and ImageMagick.
The run script checks for `xvfb-run`, `xauth`, and `libxcb-cursor` before
it builds. No input-injection tool (`xdotool`, `ydotool`) is needed, because
the walkthrough sends Qt events from inside the process.

## 1. Plan the walkthrough

List every user-visible feature and how a user reaches it: the menu entry,
options-bar control, panel field, canvas gesture, or shortcut. Include
enable/disable states, undo, save and reopen, and the other entry points
for the same action. Each item becomes one or more `report()` checks plus
a `shot()`.

## 2. Create the temporary suite

```bash
bash .opencode/skills/gui-test/gui-walkthrough.sh start <driver>
```

`<driver>` is the Qt Test driver list closest to the feature
(`PICTURA_QT_TEST_DRIVER_<driver>` in `crates/pictura-app/cpp/tests/CMakeLists.txt`:
`type`, `layers`, `paint`, `transform`, …). This step copies
`walkthrough_template.cpp` to `crates/pictura-app/cpp/tests/tst_gui_walkthrough.cpp`
and registers it.

Replace the `example()` slot with one slot per feature area. Use the
template's helpers. They exist because the obvious shortcuts skip the real
input path:

- `clickDoc` / `dragDoc`: real `QMouseEvent`s on the canvas widget, at
  document points mapped through `ImageView::imageToWidget`. Don't use
  `Fixture::drag`; it calls the canvas handlers directly.
- `clickMenuEntry`: clicks an InstantPopup button and screenshots the open
  menu from a `QTimer::singleShot`, because the popup runs its own event loop.
  It then clicks the entry at its `actionGeometry`.
- `pickWithKeyboard`: Home and Down arrows on a closed combo box. Every arrow
  step emits `activated`, so each intermediate entry is applied. That is how a
  user's keyboard behaves; check that the feature survives it.
- `waitFor`: commands dispatched through `registry()->dispatch()` can start
  their session on a later event-loop turn. Wait on the state; don't trust the
  return value.
- `shot`: grabs the whole X screen with `QScreen::grabWindow(0)`, so popups and
  menus are captured.
- `report`: one `STEP OK` / `STEP FAIL` line per check, with the state in the
  detail string. Keep going after a failure; `cleanupTestCase` fails the run
  if any step failed.

Read state through the `*_api` wrappers (`type_api::readLayer`, …) and the
panels' `*ForTest()` accessors. Drive actions through the widgets.

## 3. Build and run

```bash
bash .opencode/skills/gui-test/gui-walkthrough.sh run <driver> <scratch-dir> [slot …]
```

This builds `pictura` and the driver through `scripts/with-build-lock.sh`,
runs `tst_driver_<driver> --suite tst_gui_walkthrough` under
`xvfb-run -s "-screen 0 1920x1080x24"` with `QT_QPA_PLATFORM=xcb`, prints
the step lines, and lists the screenshots. Put the output in your scratchpad.
On a low-RAM host, set `PICTURA_GUI_TEST_MEMORY_MAX=4G` and
`CARGO_BUILD_JOBS=2` to cap the build.

Never launch `./build/pictura` itself to "check flags". It has no `--help`;
it opens a window on the user's real desktop. Everything runs under Xvfb.

## 4. Look at every screenshot

Read each PNG with the Read tool. A step line only proves the state changed,
so check the picture against what the step should show: the right widget
enabled or checked, the canvas content, the overlays, the options-bar
values. Treat a blank or unchanged frame as a failure.

## 5. Triage each failure

Decide whether the product or the driver is wrong before changing anything:

- **Driver artifacts:** a panel collapsed in the workspace (check
  `!widget->isHidden()`, not `isVisible()`), a session that starts later
  (`waitFor`), a popup not open yet, or a field too narrow to show its value.
  When the screenshot and the data disagree, probe the data (add a `qInfo`)
  before you conclude anything.
- **Product bugs:** fix them in the code, add a regression test in the
  committed suites (Rust `#[test]` or a `tst_*` case), and add the scenario
  to the change's spec and `test-plan.md`. Then rerun the walkthrough.

## 6. Clean up

```bash
bash .opencode/skills/gui-test/gui-walkthrough.sh clean
```

This removes the suite and its CMake line and reconfigures. Never commit
`tst_gui_walkthrough.cpp`. Rebuild and rerun the committed suites the fixes
touched.

## 7. Report

Give the user a table with each feature, how it was driven, and the result.
List the bugs found and fixed, each with its regression test, and the
driver artifacts you dismissed with the evidence. Name the screenshots by
their full path.
