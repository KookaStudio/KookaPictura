## MODIFIED Requirements

### Requirement: View overlay state

The application SHALL keep one application-wide View overlay state containing an
enabled flag for each `View > Show` entry available in the running edition
(Selection Edges, Target Path, Layer Edges, Guides, Grid, Count in Extended,
Smart Guides, Slices, Notes, Pixel Grid), one color-sampler visibility flag, one
`Extras` master flag, and one membership set for the `Show Extra Options`
window. The defaults SHALL be enabled for every entry except Grid and Slices, samplers on,
`Extras` on, and every listed entry a member. The state SHALL persist in the
session store; a session stored before Slices defaulted off SHALL load with Slices
disabled once, and the stored value SHALL be honoured after that; SHALL apply to every open canvas and to documents opened later,
and MUST NOT change document pixels, history, or saved output. The Show entries,
`Extras`, `Show > All`, `Show > None` and the zoom presets SHALL be disabled when
no document is open; a disabled dispatch SHALL leave the stored state unchanged.
`Show Extra Options` and `Lock Slices` SHALL remain available without a document
because they are application-global. A handler for a document-scoped command
SHALL itself check that a document is open, because dispatch does not honour the
enabled state.

#### Scenario: Fresh defaults [vm_defaults]

- **WHEN** the application starts with no stored View state
- **THEN** every Show entry available in the running edition except Grid and Slices is enabled, Grid and Slices are disabled, no slice badge is drawn on a new document's canvas, color samplers are enabled, Extras is checked, and every listed entry is a member of the Extras set

#### Scenario: An older session starts with Slices off once [vm_slices_reset]

- **WHEN** a session stored before Slices defaulted off holds Slices enabled and is loaded, the user turns Slices on, and the session is saved and loaded again
- **THEN** the first load has Slices disabled and the second load keeps Slices enabled

#### Scenario: The state survives a restart [vm_persist]

- **WHEN** the user hides Guides and Slices, shows Grid, turns Extras off, unchecks Notes as a member, and in Extended hides Count, then restarts
- **THEN** each stored value, including the Slices, Notes and Count flags, is restored and the menu checkmarks reflect it

#### Scenario: Toggling applies to every canvas [vm_apply_all]

- **WHEN** two documents are open and the user toggles Layer Edges off
- **THEN** both canvases stop drawing layer edges and neither document records a history state

#### Scenario: Overlays apply to every canvas [vm_apply_all_overlays]

- **WHEN** two documents are open with user slices, notes and Count marks in Extended, and the user turns Show > Slices, Show > Notes and Show > Count off
- **THEN** both canvases hide the slice, note and count overlays and neither document records a history state

#### Scenario: Document-scoped commands are inert without a document [vm_no_document]

- **WHEN** no document is open and a Show command, Extras, All, None or a zoom preset is dispatched
- **THEN** the command is disabled, nothing changes on screen, and the stored state is unchanged

#### Scenario: Application-global commands need no document [vm_global_commands]

- **WHEN** no document is open and the user opens Show Extra Options and toggles Lock Slices
- **THEN** the window opens, the lock flag flips and persists, and the document-scoped Show and zoom commands stay disabled

#### Scenario: Later and loading documents receive the state [vm_open_later]

- **WHEN** the user changes the state, opens another document, and separately holds an open in flight with `setOpenDelayForTest` while toggling
- **THEN** the new document receives the state when its canvas is created and the in-flight open does not crash

#### Scenario: The window follows the edition [vm_edition]

- **WHEN** the application runs in Standard and then Extended
- **THEN** Show Extra Options lists nine entries in Standard and ten in Extended, with Count available only in Extended, while 3D Axis is excluded from the window in both editions because it has no engine and stays disabled
