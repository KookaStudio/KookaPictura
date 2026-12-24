## Why

PDF Presentation stacks the source list and export mode controls vertically. Duplicate and name sorting are absent, and reordering requires the move buttons.

## What Changes

- Place the source list beside grouped output and presentation settings using Pictura's native dialog controls.
- Add an open-files toggle, duplication, name sorting, and drag ordering.
- Keep keyboard-accessible move buttons, with Save and Cancel as the dialog actions.

## Capabilities

### Modified Capabilities

- `interop/presentation-and-contact-sheet` covers the PDF Presentation layout and source controls.

## Impact

The PDF Presentation dialog and its Qt Tests change. The job still receives an ordered list and the existing presentation options.
