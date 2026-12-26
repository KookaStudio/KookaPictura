## MODIFIED Requirements

### Requirement: Zoom tool context menu

Right-clicking the Zoom tool's toolbox slot SHALL open a menu with **Fit on
Screen**, **100%**, **200%**, **Print Size**, a separator, **Zoom In**, and
**Zoom Out**. Each entry SHALL apply to the active document's canvas and SHALL be
disabled when no document is open. Fit on Screen, 100%, Zoom In, and Zoom Out
SHALL match the View menu commands; 200% SHALL set the zoom to 200%; Print Size
SHALL set the zoom so the document displays at its print size, one image inch per
physical screen inch, using the same density and fallback as View > Print Size. The
Zoom slot SHALL show no member flyout triangle.

#### Scenario: The Zoom slot opens the preset menu [ztm_menu]

- **WHEN** the Zoom tool's toolbox slot is right-clicked
- **THEN** a menu with Fit on Screen, 100%, 200%, Print Size, Zoom In, and Zoom
  Out opens, and the slot shows no member flyout triangle

#### Scenario: A preset applies to the canvas [ztm_apply]

- **WHEN** 200%, 100%, Print Size, or Fit on Screen is chosen with a document open
- **THEN** the active canvas zooms to 200%, 100%, the print-size zoom
  (current screen physical DPI in widget units divided by document PPI), or the fit zoom respectively
