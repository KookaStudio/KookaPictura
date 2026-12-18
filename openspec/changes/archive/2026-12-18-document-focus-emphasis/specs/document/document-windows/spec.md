## ADDED Requirements

### Requirement: Focused document emphasis

The label of the focused document SHALL be bold, and every other document label
SHALL be regular weight and greyed: the tab strip's tabs, each floating
window's header and tabs, and each tile header. The focused document is the
active document window. While a floating window or a tile holds it, the tab
strip's selected tab SHALL be greyed as well. The emphasis SHALL follow every
change of the active document, including `Ctrl+Tab` cycling, closing a
window, and moving a window between the tab strip, a floating window and a
tile.

#### Scenario: A tabbed document has focus [dtw_focus_tab]
- **WHEN** one document is tabbed and another floats, and the tabbed one is
  active
- **THEN** the tab strip is marked focused and the floating window's header
  title is regular weight

#### Scenario: A floating document has focus [dtw_focus_float]
- **WHEN** the floating document becomes active
- **THEN** its header title is bold and the tab strip is marked unfocused, so
  its selected tab is greyed

#### Scenario: Cycling moves the emphasis [dtw_focus_cycle]
- **WHEN** documents are tabbed and floating and the user presses `Ctrl+Tab`
- **THEN** the emphasis moves to the newly active document's label

#### Scenario: Docking keeps the emphasis on the moved document [dtw_focus_dock]
- **WHEN** the active floating document is docked into the tab strip
- **THEN** the tab strip is marked focused

#### Scenario: Closing the focused floating document [dtw_focus_close]
- **WHEN** a document is tabbed and the focused document floats, and the
  floating document is closed
- **THEN** the tabbed document becomes active and its tab reads bold again

#### Scenario: Tile headers [dtw_focus_tile]
- **WHEN** documents are tiled and one pane is activated
- **THEN** that pane's header title is bold and every other pane's is regular
  weight

#### Scenario: The theme greys unfocused labels [dtw_focus_theme]
- **WHEN** the application style sheet is built
- **THEN** it greys unselected tabs, a selected tab of an unfocused strip, and
  unfocused header titles

### Requirement: Single-document floating window has no tab strip

A floating document window holding one document SHALL show only its header,
status bar and the document, with no tab strip. It SHALL show its tab strip
while it holds two or more documents, and SHALL hide it again when it is back
to one.

#### Scenario: One document, no tabs [dtw_float_single_no_tabs]
- **WHEN** a document is floated alone
- **THEN** the floating window's tab strip is hidden and its header names the
  document

#### Scenario: Tabs return with a second document [dtw_float_multi_tabs]
- **WHEN** a second document opens in the active floating window, and then
  one of the two is closed
- **THEN** the tab strip shows two tabs, and is hidden again after the close
