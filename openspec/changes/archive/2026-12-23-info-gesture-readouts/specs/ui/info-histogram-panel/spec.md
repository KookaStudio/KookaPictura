## MODIFIED Requirements

### Requirement: Ruler readout mode

When the Ruler tool is active, the Info panel SHALL swap the top-right block to
the ruler's angle (A) and length (L) with a protractor glyph, and SHALL report
the W/H block from the ruler's measurement rather than the selection. When no
measuring line exists, the A/L and W/H blocks SHALL be blank. Switching away from
the Ruler SHALL restore the top-right colour block, with the colour mode and
depth it had before, and the selection-size W/H.
The angle and length SHALL use the system numeric locale.

#### Scenario: A measuring line fills A/L and W/H [info_ruler_measurement]

- **WHEN** the Ruler tool is active, a measuring line runs from (2, 3) to
  (2, 13), and the numeric locale uses a decimal period
- **THEN** the top-right block shows A `-90.0°` and L `10.0`, and the W/H block
  reads the ruler deltas

#### Scenario: No measuring line [info_ruler_empty]

- **WHEN** the Ruler tool is active and no measuring line has been drawn
- **THEN** the A/L and W/H blocks are blank

#### Scenario: Leaving ruler mode restores document dimensions [info_ruler_off]

- **WHEN** the active tool changes away from the Ruler
- **THEN** the top-right block is the colour readout again, CMYK by default, and
  the W/H block follows the selection

#### Scenario: Leaving ruler mode keeps the colour mode [info_ruler_keeps_mode]

- **WHEN** the top-right block reads Lab at 16-bit, and Ruler mode is turned on
  and off again
- **THEN** the top-right block reads Lab at 16-bit

#### Scenario: Ruler angle and length use the numeric locale [loc_info_ruler]

- **WHEN** a measuring line runs from (2, 3) to (2, 13) under a comma-decimal
  numeric locale
- **THEN** the top-right block shows A `-90,0°` and L `10,0`, and W/H still
  represents the same ruler deltas
