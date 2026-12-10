# Design

## Placement

The document area is a `QStackedWidget` whose pages change for tiling, full
screen pages and the tab pane. The start screen is not a page: it is a plain
child of the area, sized to the area by an event filter on its resize, and
raised above the pages. A page change raises the new page, so the frame raises
the card again on `currentChanged`. This keeps the stack's page logic and the
empty tab pane (which holds the splitter stretch) unchanged.

The frame owns visibility. On `DocumentRegistry::documentsChanged` and the new
`ImportSaveCoordinator::recentFilesChanged`, it shows the card when the
registry has no documents and refreshes its recent list. A loading document is
a registry entry, so the card hides as soon as an open starts.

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

The two faces register lazily on first use through
`QFontDatabase::addApplicationFont`, and the family name the database reports
is used. The upright Noto Sans set stays the only face installed as the
application font.
