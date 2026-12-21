## Context

`ColorPanel` edits the shared `ColorState` foreground/background colours through
its swatches, `ColorPlane`, and `ColorRamp`. The Color Picker already provides
hex parsing (`parseHexColor`/`hexDigits`) and RGB spin boxes. The panel needs
the same values directly beneath its field and ramp.

## Decisions

- Add one row below the picker row: a `#` label with a `QLineEdit`
  (`colorPanelHex`), then `R`, `G`, and `B` labels with `QSpinBox` fields
  (`colorPanelRed`, `colorPanelGreen`, `colorPanelBlue`) ranging 0–255 with no
  step buttons.
- Editing RGB fields or a valid hex value writes the active foreground or
  background colour through `ColorState`, so the swatches, plane, ramp, and
  other panels stay in sync.
- Reuse `parseHexColor` so `#`/`0x` prefixes and three-digit shorthand behave as
  in the Color Picker: six digits apply live, shorthand applies on commit, and
  invalid input restores the canonical uppercase value.
- Programmatic synchronization blocks field signals to avoid feedback loops.
