## Why

The Pictura Raw dialog's tab strip, settings column and numeric controls do not match the rest of the shell, and typing over a value takes extra steps (#1988, related to #473).

## What Changes

- Size each tab to its icon and padding, on the dark gray strip that dock widget groups use.
- Give the settings panel the workspace panel gray, with separators one shade darker.
- Centre the Auto and Default buttons and make the settings column about 320 px wide.
- Select the whole value when a numeric input is clicked, and show a leading `+` on positive values of fields that can also be negative.
- Draw a thinner, shorter slider track with a shorter pointer whose tip meets the top of the track.
- Move focus to a slider's numeric field, with its value selected, when its track or pointer is pressed or dragged.

## Capabilities

### Modified Capabilities

- `ui/pictura-raw-dialog`: adds requirements for the tab strip, the settings column and the numeric controls.

## Impact

`crates/pictura-app/cpp/acr/`, `pictura_raw_dialog.cpp`, the shared stylesheet's Pictura Raw rules, and `tst_acr_dialog`. No engine, file format or stored setting changes. Sliders and numeric fields outside the dialog are unchanged.
