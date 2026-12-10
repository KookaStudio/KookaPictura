# Spec Delta: ui/svg-cursors

## ADDED Requirements

### Requirement: macOS cursors render at 1×

Under macOS, a library cursor the app shows SHALL be rendered at device pixel
ratio 1, whatever the screen's ratio, so AppKit displays it at its 32-point
size and in full. On every other platform the app SHALL render it at the
application's device pixel ratio.

#### Scenario: A macOS cursor is a 1× pixmap [cursor_macos_one_x]

- **WHEN** the app requests a library cursor on a screen of device pixel ratio 2
- **THEN** on macOS its pixmap is 32×32 pixels at pixel ratio 1, and on other platforms it is rendered at pixel ratio 2
