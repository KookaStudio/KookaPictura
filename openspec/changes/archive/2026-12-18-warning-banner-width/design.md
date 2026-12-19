# Design

## Context

`NotificationStatusBar::messageRect()` returns the whole footer width (minus the
left inset and the right margin, narrowed by any visible direct child). It is
used for the painted pill, the close control, and the elided text rect.

## Goals / Non-Goals

**Goals:**

- Make a short message's banner only as wide as its text needs.
- Keep the existing close control, hit testing, elision, and left inset.

**Non-Goals:**

- Changing the status-bar height, font, colours, or message wording.
- Moving or centring the banner.

## Decisions

### D1. Derive the width from the single-line text advance

When a message is shown, compute the wanted width as the existing 6 px text
inset plus `fontMetrics().horizontalAdvance(message)` plus the 4 px gap before
the close control, the 1 px right inset, and the close control's side
(`height - 4`). Clamp that to the available width already computed from the bar
and its visible children. An empty message keeps the previous full-width rect.

The close control's side is computed from the clamped width as before, so a very
narrow bar still yields a non-empty control inside the banner. The text rect in
`paintEvent` then matches the text advance exactly for a fitting message and
elides when the width was clamped.

## Risks / Trade-offs

- Font metrics drive the width, so the banner reflows with the UI scale and theme
  font automatically because it reads `fontMetrics()` at paint/query time.

## Migration Plan

Change `messageRect()`, add the Qt test cases, build, and run
`tst_notification_status_bar`. To roll back, revert the source change.
