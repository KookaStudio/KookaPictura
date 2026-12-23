## Context

The Shape tool already computes Boolean operations through Qt, but treats an empty result as a successful no-op. The Pen bridge has an explicit-empty vector mask representation and removes the Pen's temporary Work Path after publishing. An ordinary Shape tool does not own the Work Path.

## Goals / Non-Goals

**Goals**

- Publish empty Shape-mode geometry as an explicit-empty mask on the editable target.
- Keep an empty saved path's identity and use the normal empty Work Path state for a Work Path.
- Retain the single-step history and keep unrelated paths and layers intact.

**Non-Goals**

- Editable per-component path operations or changes to Merge Shape Components selection scope.
- New semantics for empty Type Paths or unsupported layer vector masks.

## Decisions

Share the existing Shape outline replacement used by Pen and distinguish whether its temporary Work Path must be cleared. For Path mode, clear only the active Work Path or saved path through the existing history transaction.

## Risks / Trade-offs

- A legacy mask with no closed contour can allow every pixel through. An empty Boolean result uses the explicit-empty record and retains the existing editability checks and the Pen's inverted, disabled and partial-density empty guards.
- The result is a Pictura correctness fix. Exact CS6 presentation of an empty result is unverified.
