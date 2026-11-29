# Proposal

## Why

Ordinary dragging moves both Blend If halves even after the user has split a pointer. This makes refining a fade require Alt on every drag.

## What Changes

- Let separated halves move independently on an ordinary drag.
- Treat close halves as one pointer on the next ordinary press. Keep Alt available to split them again. Resolve overlapping black and white hit targets so both pointers remain selectable.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/blend-if-controls`: Define how ordinary dragging handles separated and reunited halves.

## Impact

The shared Qt slider and its focused regression suite.
