# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `start_shown` | Open the main window with no document | The start screen is visible, covers the document area, and is topmost at the card's centre | `tst_start_screen::shownOnEmptyWorkspace` |
| `start_hidden` | Create a document, then close it | Hidden while the document is open; visible and topmost again after it closes | `tst_start_screen::hiddenWhileDocumentOpen` |
| `start_pending` | Set the recent list to a vector PDF; click it; cancel the import dialog through the test driver | The card hides at the click, is still hidden while the dialog is up (no document yet), and returns after the cancel with no document | `tst_start_screen::pendingOpenHidesCard` |
| `start_layout` | Size a host to 800 × 500, 2400 × 1600 and 1200 × 400 | The card keeps 1112:665, is centred, fits inside, and is capped at 1280 px wide | `tst_start_screen::cardScalesWithArea` |
| `start_buttons` | Click "New...", reject the dialog; click "Open...", reject the dialog | The New document dialog, then the Open file dialog, opens; no document is created | `tst_start_screen::buttonsRunNewAndOpen` |
| `start_keyboard` | Focus "New...", press Tab, Tab, Shift+Tab, then Space | Focus goes Open, New, Open; the panels stay; the Open file dialog opens | `tst_start_screen::tabCyclesInsideCard` |
| `start_double_click` | Double-click the margin outside the card | The Open file dialog opens | `tst_start_screen::doubleClickOpens` |
| `start_recent` | Set the recent list to one missing path and twelve existing PSDs, then to two | Ten existing files in order, names as text and paths as tooltips; with two, row three is hidden | `tst_start_screen::recentListShowsTenExisting` |
| `start_recent_open` | Click the second recent entry; close the document | The file opens and the card hides; after closing, the file is first in the list | `tst_start_screen::recentEntryOpensFile` |
| `start_fonts` | Request the title and studio fonts | The resources exist; the faces resolve to Cinzel Black and Cantarell Light | `tst_start_screen::brandFontsAreBundled` |
| `start_fonts_private` | Paint a start screen and compare the font database's families before and after | The family list is unchanged | `tst_start_screen::brandFacesStayPrivate` |
| `start_visual` | Launch `./build/pictura` with no document and compare the card with the mockup in #1804, at a small and a large window size | The arc, mascot, wordmark, buttons and recent list sit where the mockup places them, and the text renders in the bundled faces | manual: visual likeness to a mockup has no oracle |

## Verification record

- `tst_start_screen` (offscreen): 10 passed.
- Related suites (loading tab, document windows/float/arrange/navigate, multi-file open, drop place, screen modes, menu enablement, UI localization, smoke): 30 CTest entries passed.
- `./build/pictura --headless --self-test`: 467 passed, 0 failed.
- `openspec validate --all --strict`, `check-test-plan.py`, `check-parity.py`, `guard.sh`: passed.
- Xvfb screenshot of the empty window compared with the #1804 mockup.
