# Design

## Context

The canvas picker already manages size, hardness, spacing, angle, and roundness. Healing can use the same tip geometry and existing pressure and stylus-wheel inputs. The Pattern preset library stores the tile payload and preview per row.

## Decisions

Keep the native brush picker and bind its controls to the healing mask. Reuse the existing tablet pressure and wheel inputs. Show Dial as unavailable because the canvas has no dial input. An unavailable input uses the full configured diameter.

Build the pattern chooser from the existing library rows, with visually unlabeled thumbnails and accessible names. Keep the existing dock and rail presentation for Clone Source. The compact Healing options follow the requested order.

Retain Alt-click handling through the shared Clone Source setter. A Pattern-source Alt-click performs no edit. Diffusion is a bounded smoothing of the resolved repair inside the brush coverage. Use Legacy disables the new diffusion step. The diffusion algorithm is a Pictura approximation.
