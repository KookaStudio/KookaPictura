## Context

The supplied Pixel Layer reference groups W and H beside X and Y. Rotation and flips occupy their own row. Document uses the second column for origin coordinates.

## Decisions

Check widget geometry relative to each section, including the expanded distribution row. Keep the functional dial alongside the value. Clear Dynamic Text when switching to Document, Masks or adjustment controls so its hidden editor has no stale layer path.

## Risks

Font metrics and spacing vary. Use relative alignment, order and absence of overlap across controls.
