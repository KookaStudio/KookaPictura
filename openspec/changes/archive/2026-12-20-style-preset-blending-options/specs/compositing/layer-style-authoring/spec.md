## ADDED Requirements

### Requirement: Clear Layer Style resets Blending Options

`clear_layer_style` SHALL remove the layer's effect blocks and reset every
Blending Options field to its default: blend mode Normal, opacity and fill
100%, knockout None, Blend Clipped on, Blend Interior off, Transparency Shapes
on, mask hide-effect flags off, Blend If ranges full and cleared, and channel
restrictions empty. It SHALL report a change only when something actually
changed.

#### Scenario: Clearing resets Blending Options [lsa_clear_blend_options]

- **WHEN** a layer with Multiply, opacity 50%, fill 25%, Deep knockout, Blend Interior on, a Blend If range and a restricted channel is cleared with `clear_layer_style`
- **THEN** the effects are gone and every Blending Options field reads its default, and a second clear returns zero
