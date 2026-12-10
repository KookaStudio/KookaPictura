# Start screen over the empty document area

## Why

With no document open, the document area is a blank dark pane. The owner asked
for a branded start screen there, with New, Open, and the ten most recent files
(#1804). CS6 has no start screen, so this is a non-parity feature added by owner
decision.

## What Changes

- A start screen card covers the document area whenever no document is open:
  at launch, and again after the last document closes. It hides as soon as a
  document (or its loading tab) exists.
- The card shows the kookaburra mascot, "Kooka Studio" in Cantarell Light and
  "Pictura" in Cinzel Black. Its layout follows the owner's mockup.
- "New..." and "Open..." buttons run File > New and File > Open.
- A "Recent Files" list shows up to ten recent files that still exist, newest
  first. Clicking one opens it through the File > Open Recent route.
- A double-click on the dark margin around the card still opens the Open
  dialog, as the empty workspace did.
- Cantarell Light and Cinzel Black are bundled under `assets/fonts/` with their
  SIL OFL 1.1 licences.

## Capabilities

### New Capabilities

- `ui/start-screen`: the empty-workspace start screen and its bundled faces.

## Impact

- `pictura-app` C++: new `StartScreen` widget, `PicturaMainWindow::installStartScreen`,
  `ImportSaveCoordinator::recentFilesChanged`, `tst_start_screen`.
- Assets: two font files, two licence texts, `assets/PROVENANCE.md`, the Qt
  resource file.
- Translations: one new "Recent Files" string.
