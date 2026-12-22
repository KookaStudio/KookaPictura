## ADDED Requirements

### Requirement: Independent effects of one layer build in parallel

Enabled effects of one layer SHALL be eligible to build concurrently when more
than one effect is present, and SHALL be combined in the existing draw order.
Overlay, shadow, glow, satin and stroke row emission and gradient/pattern tile
generation SHALL parallelize independent rows. The resulting effect passes and
composited pixels MUST remain byte-identical to the serial result. Each build's
scratch planes count against the Memory Usage room: no more builds SHALL run at
once than the room holds, never fewer than one, and the concurrent scratch SHALL
be reserved with the memory governor while they run.

#### Scenario: Multiple effects keep exact output [le_parallel_effects]

- **WHEN** a layer with multiple effects enabled is composited cold and warm,
  and over a sub-region
- **THEN** the cold, warm and region outputs are byte-identical to the serial
  effect result

#### Scenario: Concurrent effect builds stay within the memory room [le_effect_build_room]

- **WHEN** a layer's effect builds would together hold more scratch than the
  Memory Usage room
- **THEN** only as many build at once as the room holds, at least one, and the
  passes are byte-identical to a serial build

#### Scenario: Large multi-effect render is measured [le_multi_effect_profile]

- **WHEN** a 13583×5417 document with ten layer effects is edited and rendered
  in the headless app
- **THEN** the worker settles without a whole-document solid-probe effect build
  or a duplicate coarsest-level composite
