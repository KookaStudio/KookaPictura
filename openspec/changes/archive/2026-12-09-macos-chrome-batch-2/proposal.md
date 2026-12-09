# Proposal

## Why

The second macOS batch (#1784) lists chrome that works on Linux but breaks on
a Retina Mac with the system menu bar:

- Menu icons turn white on the light system menu. They are tinted for the
  Pictura theme, but the native menu follows the system appearance.
- The theme, Discord, and GitHub buttons are missing. They live in the menu
  bar's corner, and the native menu bar never draws a corner widget.
- The workspace switcher elides its name ("E…s"). It is sized only on resize,
  never when the name changes, and the macOS style's size hint leaves out the
  chevron padding.
- Cursors land off their click point. Cocoa reads a cursor hotspot in points,
  and Pictura passed pixels, so on a 2× screen the box handles of a text frame
  could not be grabbed and the gesture became a rotate.
- The Layers panel hand looks oversized and cut off next to the system cursors.
- Hovering a transform handle shows the plain arrow until pressed. Cocoa
  applies a hover cursor only in the key window, and a click on the floating
  Tools panel made that panel key.
- The Window menu's UI size row is hard to read: it is a Qt widget inside the
  native menu, styled with the dark theme's light text, and its percentage
  does not update while the native menu is open.
- The floating Tools panel can be dragged wider at its edge, leaving an empty
  strip beside the tools: Cocoa makes a frameless window with a size range
  user-resizable. It also gains a strip by itself:
  at startup its header buttons are built at 100% size whatever the UI size,
  and a UI size change leaves the float at its old width.

- Panel text ignores the UI size and uses a 13 pt system face: Cocoa
  registers class fonts for labels, buttons, and item views, and installing
  the theme's style rebuilds them over the bundled font.
- Floating panel tabs read "His…", "Prope…" at a smaller UI size: a group
  outside the column's scale pass (a float, an icon-strip flyout) keeps the
  old tab font, and Qt elides against it.
- The theme and link buttons keep their 100% icon size on macOS: the UI size
  pass looks for them only in the menu bar, but there they sit on the Options
  bar.
- A dragged floating panel can stay at 60% opacity after release: on macOS the
  cursor can outrun the moving float, the release reaches another window, and
  the drag never ends.
- After Swatches > Preset Manager > Load > Cancel and closing the manager, the
  Swatches panel menu no longer opens: the dialog's loop, with the native file
  panel inside it, ran nested in the panel menu's popup loop. The manager
  also drops behind the frame when the file panel closes, while it still
  blocks the frame's input, so the whole frame looks dead.
- In Properties, the W / H / X / Y value boxes sit far from their labels: the
  field stretches across its grid column and the label takes the spare width.

## What Changes

- On macOS, menu command icons are mask icons, so Cocoa draws them as template
  images tinted for the menu's own appearance.
- With a native menu bar, the corner buttons sit on the Options bar's right
  edge, left of the workspace switcher. An in-window menu bar keeps them in its
  corner.
- The workspace switcher re-fits whenever its name changes, and is at least as
  wide as the name plus its chevron padding.
- A rendered cursor's hotspot is given to Qt in points on macOS and in pixmap
  pixels elsewhere.
- Under the cocoa platform, the standard shapes Cocoa draws natively (arrow,
  hands, I-beam, crosshair, resize, splitters, forbidden) use the system
  cursors (owner decision). Tool cursors, move, wait, and busy keep the
  library artwork. Every other platform is unchanged.
- On macOS the floating Tools panel refuses key-window status.
- Under cocoa the Window menu shows the UI size readout and its Enlarge,
  Decrease, and Reset commands as native rows instead of the embedded row.
- The floating Tools panel is fixed to its grid's size. The Tools header is
  built at the current UI size, and a UI size change
  re-fits the floating or docked Tools panel to its grid.
- The bundled font is installed for every platform class font, again after
  each theme apply.
- A UI size change rescales floating panel groups too, and every panel
  group's tab bar re-applies the tab font whenever the application font
  changes.
- The UI size pass scales the corner button icons wherever they are hosted.
- A panel drag ends on a release anywhere in the application, or once a mouse
  event shows the button is up.
- The Swatches and Tool Presets panel menus open the Preset Manager after the
  menu has closed. The Preset Manager re-activates itself after its file
  dialogs, and a click on a frame blocked by a dialog brings that dialog
  forward.
- The Properties transform fields are left-aligned at their natural width.

Out of scope: transform controls on fill layers
(fill layers are not transform targets today; a feature, not a macOS bug).
Item 6 of the issue (adjustment layer stuck) was deferred by the owner.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/svg-cursors`: the macOS exception to library-drawn standard shapes, and
  hotspots in the platform's units.
- `ui/application-shell`: native-menu chrome (corner buttons, template icons).
- `ui/workspaces`: the switcher shows the full workspace name.

## Impact

- C++ only: `icons.cpp`, `cursor_rendering.h`, `menu_registrar.cpp`,
  `frame_chrome.cpp`, `frame_build.cpp`, `frame.h`, `options_bar.{h,cpp}`,
  `native_window_macos.{h,cpp}`, `panels/panel_column_float.cpp`,
  `panels/panel_column.cpp`, `panels/panel_float.cpp`, `fonts.{h,cpp}`,
  `theme.cpp`, `panels/properties_pixel_layer.cpp`.
- Qt Test cases in `tst_icon_assets`, `tst_native_menu_bar`, `tst_workspaces`,
  `tst_toolbar_shape`, `tst_ui_scale`;
  hotspot reads in `tst_icon_assets` and `tst_type_tools` go through
  `cursor_detail::hotspotPixel`.
- No new dependency. No feature row moves in `PARITY.md` or `ROADMAP.md`.
