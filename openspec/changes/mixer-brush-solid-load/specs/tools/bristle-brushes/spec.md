## MODIFIED Requirements

### Requirement: Per-bristle Mixer reservoir

A Mixer Brush stroke with a bristle tip SHALL keep one paint reservoir per
bristle. Wet pickup SHALL update the reservoirs individually and the deposit
SHALL use the strongest covering bristle's reservoir, so a wet bristle stroke
varies in colour across the tip and a dry one deposits the loaded colour
crisply. The bristle reservoirs SHALL carry their spatial variation into the next stroke unless cleaned or reloaded. A sampled varying load SHALL seed bristles according to their tip positions; a uniform load SHALL seed them uniformly.

#### Scenario: A wet bristle stroke varies across the tip

- **WHEN** a bristle Mixer stroke crosses a colour boundary with Wet above zero
- **THEN** painted pixels across one cross-section do not all carry the same
  colour

#### Scenario: A dry bristle stroke stays crisp

- **WHEN** a bristle Mixer stroke with Wet 0 crosses a colour boundary
- **THEN** it deposits the loaded colour without dragging the canvas colour

#### Scenario: Bristles receive a sampled load [mx_bristle_load]

- **WHEN** a dry bristle Mixer stroke uses a varying sampled load over two consecutive strokes and then a solid sampled load
- **THEN** both strokes retain sampled colour variation and the solid load deposits uniformly

