# Spec Delta

## ADDED Requirements

### Requirement: The Blend backdrop mode mixes both pictures

With Show Backdrop on and Mode set to Blend, the Liquify preview SHALL multiply
the undistorted backdrop with the distorted layer, weighted by the backdrop's
Opacity. This approximates CS6, whose formula is unpublished; the system MUST
NOT claim it as verified parity.

#### Scenario: Blend multiplies the backdrop into the layer [lq_backdrop_blend]

- **WHEN** an opaque layer is previewed over an identical backdrop with Mode set
  to Blend
- **THEN** at Opacity 100 each pixel is the product of the two pictures, not
  their difference, and at Opacity 50 it lies halfway between the layer and that
  product
