## Why

The General, Interface, File Handling, Units & Rulers and Guides, Grid & Slices panes carry far fewer settings than CS6, and several of the ones they draw are disabled (#506).

## What Changes

- **General:** add Export Clipboard, Zoom With Scroll Wheel, Zoom Clicked Point To Center and Reset All Warning Dialogs. Take Use Shift Key For Tool Switch from Interface.
- **Interface:** add a canvas colour per screen mode, Show Tool Tips and Show Transformation Values. Take Brightness and Theme from General.
- **File Handling:** add Save As To Original Folder and Recent File List Contains.
- **Units & Rulers:** enable the Type unit and the New Document Preset Resolutions.
- **Guides, Grid & Slices:** enable the Smart Guides colour, the slice line colour and Show Slice Numbers.

## Capabilities

### New Capabilities

- `ui/preference-panes`: the settings above and the behaviour each one controls.

### Modified Capabilities

- `ui/application-shell`: Brightness is on the Interface pane.
- `ui/panel-column`: Use Shift Key For Tool Switch is on the General pane.
- `ui/rulers-and-guides`: the Type unit and the preset resolutions are editable.
- `tools/canvas-tools`: the wheel and the Zoom tool click follow their preferences.

## Impact

The preference schema gains sixteen keys. The version stays 1, because a missing key reads as its default. The dialog's units and guides pages move to their own source file to stay under the file-size cap. CS6 settings that need new subsystems stay out: Auto-Update Open Documents, Beep When Done, image previews, Enable Text Drop Shadows, slice badges and others are tracked in #2054.
