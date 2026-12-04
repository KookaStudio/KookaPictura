## ADDED Requirements

### Requirement: Canvas gamut warning

View > Gamut Warning SHALL be a checkable document-enabled command with the
Ctrl+Shift+Y default shortcut. Its application view state SHALL start off,
apply to open and later canvases, and persist across relaunch. Enabled canvases
SHALL classify display sRGB samples against the active proof device before
applying optional soft proofing, and blend the configured warning colour into
marked pixels without changing their alpha. Gamut Warning SHALL work with
Proof Colors off. Quick Mask, solo-mask views, Color Range's temporary
selection preview, and read-only compatibility previews SHALL bypass it. The toggle,
proof setup changes, and warning style changes SHALL refresh visible canvases
without editing pixels, affecting exports, or adding history.

#### Scenario: The proof device marks out-of-gamut display pixels [gamut_canvas]

- **WHEN** a canvas shows a neutral and a saturated out-of-gamut patch and the user enables Gamut Warning with Proof Colors off
- **THEN** the warning marks the saturated patch according to the active proof device, keeps the neutral patch, and preserves alpha, unmodified source pixels, exports, and history

#### Scenario: Warning responds to style and proof changes [gamut_refresh]

- **WHEN** the warning colour and opacity change, then the active proof device changes to sRGB
- **THEN** the warning immediately uses the new style, then clears from the sRGB patches

#### Scenario: The warning skips mask views [gamut_masks]

- **WHEN** Quick Mask or a solo mask is displayed while Gamut Warning is on
- **THEN** its canvas uses the normal mask presentation

#### Scenario: Warning state follows the application [gamut_state]

- **WHEN** the user turns on the warning, opens a second canvas and restarts the application
- **THEN** both canvases receive the state, and the check and warning style are restored after restart

#### Scenario: Temporary and compatibility presentations bypass the warning [gamut_preview_bypass]

- **WHEN** a Color Range preview or a read-only compatibility preview is displayed while Gamut Warning is on
- **THEN** the preview retains its normal pixels until the ordinary canvas is shown

### Requirement: Gamut warning appearance preferences

Preferences SHALL offer an opaque warning colour and warning opacity from 0
to 100 percent in Transparency & Gamut. The default SHALL be medium grey
at 100 percent. Accepted preferences SHALL persist and cancellation SHALL
restore the previous appearance.

#### Scenario: Warning preferences can be accepted or cancelled [gamut_prefs]

- **WHEN** the user changes warning appearance and accepts, then tries another change and cancels
- **THEN** the accepted values survive reopening Preferences and the cancelled values do not apply
