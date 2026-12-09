# Proposal: floating-panel-idle-opaque

## Why

Issue #1778 (reported during review on macOS): with the Tools panel floating
over the canvas, hovering the toolbar turns it see-through; only the tool tiles
just repainted stay opaque. A `PanelFloat` keeps a `QGraphicsOpacityEffect`
installed for its whole life (at opacity 1.0 when not dimmed). With an effect
on a top-level window, a partial repaint such as a hover highlight is drawn
through a pixmap that is transparent outside the repainted area, and macOS's
layer-backed backing store shows those transparent pixels as see-through.

## What Changes

- An idle floating panel carries no graphics effect.
- A top-level floating panel dims during a drag by its window opacity.
- An in-window floating panel (Wayland) carries an opacity effect only while
  it is dimmed.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/panel-column`: adds "An idle floating panel paints opaque".

## Impact

- `crates/pictura-app/cpp/panels/panel_float.cpp`, `panels/panel_column.h`.
- No new dependencies.
