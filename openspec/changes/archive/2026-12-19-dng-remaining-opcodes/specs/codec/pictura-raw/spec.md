## ADDED Requirements

### Requirement: Pictura Raw opcode warning

When the pending raw file has skipped opcodes, the photo information SHALL
carry a `skipped_opcodes` row holding their names joined by `, `. The Pictura
Raw dialog SHALL then show a `rawOpcodeWarning` label above the preview
reading "This DNG asks for corrections Pictura cannot apply yet: <names>.
The image may differ from Camera Raw's." Without skipped opcodes the label
SHALL be hidden. The file still opens.

#### Scenario: The dialog names a skipped opcode [rb_opcode_warning]

- **WHEN** the raw open dialog is shown for a DNG whose `OpcodeList2` holds a non-optional opcode 14, and then for a DNG without opcodes
- **THEN** the first dialog's `rawOpcodeWarning` is visible and names `WarpRectilinear2`, and the second's is hidden

#### Scenario: The photo information row [rb_opcode_row]

- **WHEN** the photo information is read for a pending raw with skipped opcodes `WarpRectilinear2` and `opcode 40`, and for one without
- **THEN** the first has the row `skipped_opcodes` `WarpRectilinear2, opcode 40`, and the second has no such row
