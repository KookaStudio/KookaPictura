# Design

## Context

See `proposal.md` for motivation. Clipping eligibility lives in two layers:

- `pictura-core::LayerStack` owns the structural invariants: `well_formed`,
  `insert`, `set_clipping`, and `normalize`.
- `pictura-render::document_ops::layer_ops::clipping` owns the command
  predicates used by the menu, Alt-click, and the Properties control.

Both carried the #717 rule that a Background cannot be a base:
`base_below(...)` had to resolve to a non-Background sibling. The Background
still must be bottom-most and must never itself be the clipped layer; only the
"cannot be a base" part is wrong.

Containers are bottom-first `Vec<Layer>`; "above" is a higher index. A clipped
node's base is the nearest non-clipped sibling below it, and a run of clipped
nodes shares that base.

## Goals / Non-Goals

**Goals:**

- Let any layer above a Background clip to it, including adjustment and fill
  layers.
- Keep the Background itself unclippable and bottom-most.
- Keep a clipped run above the Background clipped across stack edits.
- Keep dry runs (`can_*`) and mutations in lockstep.
- Leave PSD load/save round-trip semantics unchanged.

**Non-Goals:**

- Reworking clipping compositing or membership rules.
- Allowing a Background to be clipped, moved, grouped, or duplicated.
- Changing the New Layer dialog UI.

## Decisions

### One base rule: any non-clipped sibling below

`clipping_base_allowed(container, index)` becomes
`base_below(container, index).is_some()`. The render predicate drops its
`!container[base].background` term. `LayerStack::insert` and
`LayerStack::set_clipping` already route through the helper, so the mutation and
the dry run stay together.

Alternative considered: special-case adjustment/fill layers. Rejected because
Photoshop's rule is kind-independent, and a narrower rule would leave the same
surprise for pixel layers.

### Well-formedness only rejects a truly baseless clip

`LayerStack::check` keeps rejecting a clipped container bottom (`ClippedBottom`)
and a clipped node with no non-clipped sibling below it. The Background is now a
valid sibling base, so the `nearest_non_clipped` test no longer inspects the
base's Background flag.

### Normalization keeps runs above the Background

`LayerStack::normalize` still clears a Background's own clipping flag, but it no
longer releases the contiguous run above a Background. Releasing a run stays the
job of the edit that actually removes or moves its base (`release_run_above` in
remove/move/promote).

`promote_background` keeps releasing the run above the converted node: the node
moves to root index 0, so the run no longer sits above the same base. That
preserves the existing "Converting the base to Background releases its run"
behavior.

### Damage follows the new base

`content_influence` already bounds a clipped member by its base's influence. It
skipped that shortcut when the base was a Background; with the base now valid it
uses the Background's influence, which is the document rect.

## Risks

- A malformed decoded stack with a clipped run above a Background now stays
  clipped instead of being released. The Background still has to be bottom-most,
  so the run is well-formed.
- `promote_background` keeps its release behavior; that is a deliberate
  structural edit, not the Background-base rule.
