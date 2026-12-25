# Design

## Context

The [Adobe pixel readout guide](https://helpx.adobe.com/photoshop/desktop/adjust-color/selective-color-adjustments/view-pixel-color-values-in-an-image.html) describes live sampling during adjustments. The local Match Color contract in `docs/04-image-ops/adjustments/match-color.md` requires a canvas eyedropper and live values.

## Goals / Non-Goals

Preserve the selected tool, readout formats and history. Separate before and after columns across adjustment dialogs and changes to transfer math are outside #575.

## Decisions

Arm the existing ToolController canvas sampler around the command's dialog loop. It supplies the [widget cursor](https://doc.qt.io/qt-6/qwidget.html#cursor-prop) and allows hover through DialogInputBlocker while routing presses and drags away from the active tool. Forward samples to Info and refresh its existing cursor position on preview changes. An application cursor override would affect dialog controls too.

## Risks / Trade-offs

A stale sampler could swallow later tool input. Exercise both exit paths via the menu action, with assertions after the nested event loop returns. Keep preview callbacks scoped to the dialog lifetime.
