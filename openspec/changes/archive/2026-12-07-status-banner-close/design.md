# Design

## Context

`NotificationStatusBar` paints `QStatusBar::currentMessage()` on a yellow pill
in `messageRect()`. Showing a message hides the footer readouts, and clearing
it restores them. Callers that pass a timeout of `0` leave the message up until
another one replaces it.

## Goals / Non-Goals

**Goals:**

- Let the user dismiss any banner with one click.
- Keep the existing message, timeout and readout behaviour.

**Non-Goals:**

- Changing the timeouts callers pass.
- A keyboard shortcut. Esc already belongs to the tools.

## Decisions

### D1. Paint the control on the bar itself

The bar already paints the banner itself, with no child widget. The close
control is a square `closeRect()` at the right end of `messageRect()`, drawn as
two crossed strokes in the banner text colour. Adding a child `QToolButton`
would also count as a direct child in `messageRect()`'s readout scan and shrink
the banner, so the control stays painted. The message text is elided to end
before the control.

### D2. Clear on press over the control

`mousePressEvent` calls `clearMessage()` when a message is shown and the left
button lands inside `closeRect()`. `clearMessage()` takes the same path a
timeout takes, so the readouts return through the existing code. Hovering the
control shows a pointing-hand cursor and a "Close" tooltip.

## Risks / Trade-offs

- A painted control is not reachable from the keyboard or by accessibility
  tools. That is acceptable for a transient notice, and the message still
  expires or is replaced as before.

## Migration Plan

Change the bar, add the Qt test cases, build, and run
`tst_notification_status_bar`. To roll back, revert the source change.
