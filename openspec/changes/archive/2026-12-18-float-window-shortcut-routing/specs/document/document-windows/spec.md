## ADDED Requirements

### Requirement: Floating window shortcut routing

While a top-level floating document window has focus, a key that no widget in
that window claims SHALL fire the main window's window-context menu action or
shortcut for that key, exactly as it fires while the main window is active. It
SHALL fire it once. Application-context shortcuts SHALL keep firing through Qt
alone. A key that a widget in the floating window claims (a text field, a
canvas that owns the key) SHALL go to that widget and fire no shortcut. When a
shortcut fires, its key press SHALL NOT also reach the focused widget. A key
held by more than one main-window shortcut SHALL fire none, as in the main
window. Actions of dialogs and floating panels SHALL NOT be fired.

#### Scenario: Tool letter with the float active [dtw_float_route_tool]
- **WHEN** a top-level floating window is the active window, the Move tool is
  active, and `B` reaches the window unclaimed
- **THEN** the floating window claims the key and the Brush tool becomes active

#### Scenario: Menu shortcut with the float active [dtw_float_route_menu]
- **WHEN** a top-level floating window is the active window and `Ctrl+A`
  reaches it unclaimed
- **THEN** Select All is triggered once and selects the floating window's
  document only

#### Scenario: Main-window key with the float active [dtw_float_route_frame_shortcut]
- **WHEN** a top-level floating window is the active window, the Brush tool is
  active, and `]` reaches it unclaimed
- **THEN** the brush size increases

#### Scenario: Application shortcut fires once [dtw_float_route_app_once]
- **WHEN** a top-level floating window has focus and the user presses `Ctrl+Z`
- **THEN** the floating window does not claim the key and the document's last
  edit is undone exactly once

#### Scenario: Each shortcut fires once from either window [dtw_float_route_once]
- **WHEN** the user presses `Ctrl+A` in a top-level floating window and then,
  after activating a tabbed document in the main window, presses `Ctrl+A` there
- **THEN** Select All is triggered once each time, first for the floating
  window's document and then for the tabbed document

#### Scenario: Two floating windows [dtw_float_route_two_floats]
- **WHEN** two documents float in separate top-level windows and the user
  activates the second and presses `Ctrl+A` in it
- **THEN** only the second floating window's document gains a selection

#### Scenario: A claimed key goes to its widget [dtw_float_route_claimed]
- **WHEN** a widget inside a top-level floating window accepts a key's
  `ShortcutOverride`
- **THEN** the floating window does not claim the key and no main-window
  shortcut fires

#### Scenario: A key the focused widget would use for focus [dtw_float_route_focus_key]
- **WHEN** a button in a top-level floating window has focus and the user
  presses `Tab`
- **THEN** the panels hide exactly as from the main window, and focus stays on
  the button

#### Scenario: The press follows focus out of the float [dtw_float_route_focus_moved]
- **WHEN** a main-window shortcut fired from a top-level floating window moves
  focus to a widget outside it, and the key press is delivered there
- **THEN** that widget does not receive the press, and after the key's release
  a new press of the same key reaches it

#### Scenario: Dialog actions are not fired [dtw_float_route_scope]
- **WHEN** a dialog parented to the main window owns a window-context action
  for a key that no main-window shortcut holds, and that key reaches a
  top-level floating window
- **THEN** the floating window does not claim the key and the dialog's action
  does not fire

#### Scenario: Ambiguous key fires nothing [dtw_float_route_ambiguous]
- **WHEN** two enabled main-window shortcuts hold the same key and it reaches a
  top-level floating window unclaimed
- **THEN** the floating window claims the key and neither shortcut fires
