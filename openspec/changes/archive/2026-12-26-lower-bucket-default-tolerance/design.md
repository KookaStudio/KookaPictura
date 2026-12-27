## Context

The flood accepts a pixel when every channel is within Tolerance of the clicked
one. The spec corpus marked the default of 32 as inferred.

## Decisions

- **Lower the default to 16.** It stops at the reported outline (23 levels) and
  keeps the documented meaning of Tolerance. Stopping at edges inside the
  Tolerance was rejected: it contradicts that meaning and would break up fills
  on gradients and textures.
- **Do not migrate saved options.** A saved 32 cannot be told apart from a
  value the user chose.

## Risks

- Outlines within 16 levels of the background still let the fill through.
- Fills on noisy pictures cover less by default.
