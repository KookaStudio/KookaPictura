## Context

Most of the added settings govern code that already runs with a fixed value: the wheel zoom, the drag value hint, the slice overlay, the recent-files limit and the preset resolutions. `ImageView` and the Edit menu source are at the file-size cap.

## Decisions

- **One change signal.** The dialog saves a field itself and emits `paneSettingsChanged`. The frame then reloads the preferences and applies them all. Sixteen signal and setter pairs would add nothing, because applying is cheap and idempotent.
- **Process-wide canvas settings.** `canvas_preferences` holds the values canvases read while painting or handling input, as Smart Quotes and glyph protection already do. `ImageView` gains no members.
- **Defaults keep today's behaviour.** Zoom With Scroll Wheel is on (CS6: off), the Type unit is Pixels (CS6: Points), and transformation values sit at the bottom right (CS6: top right, from a secondary source). An upgrade does not change how the wheel or the type fields act. The slice line colour becomes CS6's Light Blue, which is close to the blue drawn before.
- **Scroll wheel off.** The wheel scrolls vertically, Ctrl scrolls horizontally and Alt zooms. With the setting on, the existing modifier rules apply unchanged.
- **Canvas colours are stored as a colour or an empty string.** Empty means the automatic colour: the theme's workspace shade in Standard, 50% gray in Full Screen With Menu Bar and black in Full Screen. The Space+F cycle keeps its first entry, which now resolves to the preference.
- **Type unit covers size and leading.** Values are stored in document pixels, so only the fields convert. Baseline shift and the paragraph fields keep their own labelled units.
- **Export Clipboard off keeps the internal copy current.** A copy still counts as mirrored, so the next paste uses it and not an older system image.

## Risks / Trade-offs

- Lowering Recent File List Contains drops the older entries for good, as the list is stored at its limit.
- Users who know where Brightness and Theme were will find them on the Interface pane.
- The new labels show in English in every language. The catalogs on master already lack over a thousand strings each, and refreshing them would bury this change.
