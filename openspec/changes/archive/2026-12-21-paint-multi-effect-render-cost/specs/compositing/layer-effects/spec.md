## ADDED Requirements

### Requirement: Independent effects of one layer build in parallel

Enabled effects of one layer SHALL be eligible to build concurrently when more
than one effect is present, and SHALL be combined in the existing draw order.
Overlay, shadow, glow, satin and stroke row emission and gradient/pattern tile
generation SHALL parallelize independent rows. The resulting effect passes and
composited pixels MUST remain byte-identical to the serial result.

#### Scenario: Multiple effects keep exact output [le_parallel_effects]

- **WHEN** a layer with multiple effects enabled is composited cold and warm,
  and over a sub-region
- **THEN** the cold, warm and region outputs are byte-identical to the serial
  effect result

#### Scenario: Large multi-effect render is measured [le_multi_effect_profile]

- **WHEN** a 13583×5417 document with ten layer effects is edited and rendered
  in the headless app
- **THEN** the worker settles without a whole-document solid-probe effect build
  or a duplicate coarsest-level composite
