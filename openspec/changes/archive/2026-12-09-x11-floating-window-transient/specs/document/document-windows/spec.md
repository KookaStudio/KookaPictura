# Spec Delta

## ADDED Requirements

### Requirement: A floating document window is transient for the frame on X11

On the X11 platform, a floating document window SHALL be transient for the
application frame, so the window manager keeps it above the frame while it
remains a normal top-level window with its taskbar entry. Other platforms SHALL
be unchanged; on Wayland the compositor owns placement and stacking.

#### Scenario: An X11 float is transient for the frame [dtw_float_x11_transient]

- **WHEN** a document floats on X11 and its native window is shown
- **THEN** its `WM_TRANSIENT_FOR` property is the application frame's window
