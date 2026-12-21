## ADDED Requirements

### Requirement: Measurement Log uses a resizable workspace footer

In Extended, Measurement Log SHALL occupy a resizable footer below the document canvas and within the side rails. Window > Panels > Measurement Log SHALL toggle it, and Record Measurements with a document open SHALL reveal it. The panel flyout SHALL close the footer. Temporarily hiding the panels SHALL hide the footer and restore its previous open state when panels return. Footer visibility and height SHALL persist across sessions. A legacy session with a visible Measurement Log tab in a side column SHALL restore it in the footer.

#### Scenario: Commands open and close the Measurement Log footer [ml_footer_commands]

- **WHEN** a user opens Measurement Log from the Window menu, closes it from its flyout, and records a measurement
- **THEN** the same table is hosted beneath the canvas, resizes independently of the side rails, and reopens with its recorded rows

#### Scenario: Footer placement survives panel hide and session restore [ml_footer_session]

- **WHEN** the user resizes an open footer, temporarily hides panels and restores them, then reopens the application or restores an older layout
- **THEN** session restore keeps the footer's requested open state and height, and an older visible side-rail log restores below the canvas
