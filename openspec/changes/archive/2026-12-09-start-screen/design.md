# Design

## Placement

The document area is a `QStackedWidget` whose pages change for tiling, full
screen pages and the tab pane. The start screen is not a page: it is a plain
child of the area, sized to the area by an event filter on its resize, and
raised above the pages. A page change raises the new page, so the card is
raised again on `currentChanged`. This keeps the stack's page logic and the
empty tab pane (which holds the splitter stretch) unchanged.

The frame owns visibility. On `DocumentRegistry::documentsChanged` and the new
`ImportSaveCoordinator::recentFilesChanged`, it shows the card when the
registry has no documents and refreshes its recent list. A loading document is
a registry entry, and a PDF probe holds the pending-open count, so the card
hides as soon as an open starts.

## Drawing

The card is laid out in the units of the 1112 × 665 mockup and scaled to fit
the area, with a 5 % margin and a 1280-pixel width cap, keeping its aspect.
The card, the grey arc, the mascot (`:/icons/app.png`) and the wordmark are
painted. The two text lines are sized so they span their mockup widths. The
buttons, the "Recent Files" heading and the ten rows are real widgets, so they
take focus, keyboard activation and tooltips. A widget style sheet keeps the
application's chrome rules off the light card.

## Actions

The buttons dispatch the `file.new` and `file.open` commands, so enablement and
action recording match the menu. A recent row calls
`ImportSaveCoordinator::openRecent`, the File > Open Recent route. The card
skips paths that no longer exist and does not prune the stored list. The menu
still owns pruning.

## Fonts

The two faces load as `QRawFont`s from the bundled resource bytes and draw as
kerned glyph runs. They are never registered with `QFontDatabase`, so they do
not join the Type font pickers, and a type layer can never come to depend on a
face that only the card loaded. The upright Noto Sans set stays the only
registered bundled family.

## Pending opens, focus and existence checks

The frame-level wiring lives in `installStartScreen` (in `start_screen.cpp`),
so the frame header stays inside its seam budget. The card hides while
`ImportSaveCoordinator::opensPending()` holds: every open, including a PDF
probe that has no registry entry yet, holds the open-cursor count, and the new
`opensPendingChanged` signal fires on its edges. The window's Tab and Shift+Tab
panel shortcuts yield while focus is inside the card, and the card cycles focus
through its own controls. The card does not take focus on its own, so Tab still
hides the panels in an empty workspace until a card control is focused. The
recent paths' existence checks run on a detached thread and return through a
`QFutureWatcher`, so a hung network stat stalls neither the GUI nor exit.
