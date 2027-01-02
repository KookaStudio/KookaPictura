# verification/flatpak-portals Specification

## Purpose

Define observable checks for host file access by the installed Flatpak and its Open and Save As choosers.

## Requirements

### Requirement: Check the installed Flatpak file boundary

The release workflow SHALL exercise host file denial in the installed application sandbox. A separate desktop probe SHALL check the actual document grants with no added sandbox permissions.

#### Scenario: An unselected home file stays private [home_denied]
- **WHEN** the installed bundle runs its confinement check
- **THEN** it can use its own storage but cannot read a fresh host home file through its original path

#### Scenario: The host chooser grants the two selected files [desktop_grants]
- **WHEN** a desktop operator opens a generated PNG and saves it as a new PSD via the installed app
- **THEN** the probe checks both exports for the app, the saved PSD dimensions and continued denial of a neighbouring file

### Requirement: Keep the fallback chooser usable

The application SHALL allow Qt to use native dialogs under Flatpak and permit safe cancellation when the platform has no portal helper.

#### Scenario: Offscreen cancellation [portal_fallback]
- **WHEN** Open and Save As run with the Flatpak marker on Qt's offscreen platform
- **THEN** neither forces a widget dialog and cancelling each returns no selection
