# Proposal

## Why

The Navigator panel lacks four controls that `docs/02-ui-ux/panels/navigator-panel.md`
specifies and that the docs↔code parity register lists as missing (PAN-12, #520):
the proxy colour, the Ctrl/Cmd-drag zoom area, the Zoom Out / Zoom In buttons, and
the typed zoom box. The proxy box also jumps to the cursor when the user grabs it,
where CS6 moves it by the grab offset. The panel instead carries Fit and 100% buttons
that are not part of CS6's anatomy (A–G).

## What Changes

- **Panel Options…** in the Navigator panel menu is enabled. It opens a dialog with a
  Proxy View Area Color pop-up (the CS6 guide colour presets plus Custom…) and a
  swatch that opens a colour picker. The chosen colour paints the proxy box and
  persists in the UI session store. The default is Light Red.
- Ctrl-drag (Cmd-drag on macOS) in the thumbnail draws a zoom area. On release, the
  view zooms so that the area fills the canvas and centres on it.
- A drag that starts inside the proxy moves it by the grab offset without jumping. A
  click outside the proxy recentres the view on the clicked point, and dragging on
  from there carries on panning.
- The zoom row follows CS6: a typed zoom box (the shared numeric field, 1–3200%),
  a Zoom Out button, the slider, and a Zoom In button. The buttons step the same
  way as `View > Zoom Out` / `Zoom In`, and each one disables at its bound.
- The Fit and 100% buttons are removed. `View > Fit on Screen` and `View > Actual Pixels`
  still provide both actions.
- The CS6 guide colour presets and their combo box move out of
  `preferences_dialog.cpp` into a shared helper, so that Preferences and the
  Navigator offer the same list.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/navigator-panel`: the CS6 zoom row (typed box and step buttons) replaces the Fit and
  100% zoom controls; adds proxy colour, proxy drag and click, and the Ctrl-drag zoom area.

## Impact

Affects the Navigator panel widget, its panel-menu hook, the session store (one new
key), the guide colour helper shared with Preferences, and a new `tst_navigator_panel`
Qt suite. No new dependencies or document-format changes. The view state stays out of
History.
