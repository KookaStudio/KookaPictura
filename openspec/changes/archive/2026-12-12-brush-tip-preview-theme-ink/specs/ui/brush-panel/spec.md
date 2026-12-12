## ADDED Requirements

### Requirement: Brush panel stroke preview follows the theme family

The Brush panel's engine stroke preview SHALL draw in the active family's icon
ink — light on the dark family and dark grey on the light family — so the stroke
stays visible on either panel surface. The panel SHALL regenerate the preview
when the palette or style changes, so a live family switch follows.

#### Scenario: The stroke preview stays visible in the light family [bp_light_stroke_ink]

- **WHEN** the light family is applied to an open Brush panel
- **THEN** the stroke preview's painted pixels repaint in dark icon ink and
  contrast with the light panel surface
