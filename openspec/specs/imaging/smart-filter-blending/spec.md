# imaging/smart-filter-blending Specification

## Purpose
Per-Smart-Filter blend mode and opacity: how each filter's `blendOptions` shape
the rendered chain, baked previews, and the chain cache key.

## Requirements

### Requirement: Per-filter blend mode and opacity shape the chain

After each enabled Smart Filter produces its output, the renderer SHALL
composite that output over the filter's input using the filter's blend mode and
opacity with the same W3C blend and straight-alpha source-over semantics as
Edit > Fade, before the next filter runs. Normal at 100% SHALL be the exact
filter output and opacity 0 SHALL be the exact input. Baking a smart-source
preview SHALL apply the same per-filter blending, and the layer-source chain
cache key SHALL include the typed blend mode and opacity.

#### Scenario: Blend mode and opacity shape the render [sfb_render]

- **WHEN** `pictura-render::blend_mode_and_opacity_shape_the_chain` renders a
  chain at Normal/100%, at opacity 0, and with Multiply at 50% over opaque and
  translucent pixels
- **THEN** Normal/100% equals the filter output, opacity 0 equals the input,
  and Multiply/50% matches Fade semantics

#### Scenario: Baking applies blend options [sfb_bake]

- **WHEN** `pictura-render::bake_applies_blend_options` bakes a source preview
  through a Multiply/50% Smart Filter
- **THEN** the baked pixels equal the chain render

#### Scenario: A typed blend edit invalidates the chain cache [sfb_cache]

- **WHEN** `pictura-render::typed_blend_change_invalidates_chain_cache`
  composites a filtered Smart Object, changes its typed opacity, and composites
  again
- **THEN** the second composite reflects the new opacity
