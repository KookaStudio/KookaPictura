# Design

## Context

The active document carries the effective colour mode and depth separately from
its working representation. The filter bridge already provides
`filter_document_takes` and a shared `depth_refusal` for Adaptive Wide Angle,
Vanishing Point and Lens Correction; synchronous and asynchronous commit paths
consult it. The menu consults the bridge, but previews and the Filter Gallery
need separate consideration. Blend-mode menus already use the core availability
rules. See the proposal for the issue and scope.

## Goals / Non-Goals

**Goals:** Apply the documented restrictions consistently across interactive,
preview, repeated and automated paths without modifying rejected documents or
history. Preserve existing settings when a document changes to a mode where a
setting cannot be newly selected.

**Non-Goals:** Implement unavailable editing operations, alter pixel algorithms,
or decide explicitly unresolved Photoshop behaviour without a decision.

## Decisions

- Use the semantic document mode and effective depth used by the UI. Retained
  source depth counts only while native samples remain; a source notice alone
  must not change the depth gate.
- Extend existing availability decisions where possible and share each decision
  between its controls and execution paths. UI-only gates leave actions and
  direct calls able to bypass the restriction; execution-only gates present
  misleading controls.
- Bind an opened editor or operation to its originating document; never retarget
  it to a newly active document. Recheck that captured target and its context
  before preview and commit. A job that can safely commit to its still-valid
  origin may do so after a switch; stale or ineligible work and stale modal
  acceptance are refused. Preserve established cancellation semantics.
- Retain the existing blend-mode rules and stored unsupported values rather than
  rewriting them as a side effect of a mode change.

## Risks / Trade-offs

- The long-form contract contains inferred and unresolved rules. The owner
  approved the evidence decisions in `audit.md`; preserve existing behavior for
  cells without a confirmed rule.
- A single broad UI flag cannot express per-operation restrictions. Verify each
  entry point, including filter stacks, last-filter, action replay, previews,
  adjustment creation and direct tool dispatch.
- Current engines may have narrower implementation limits than CS6 availability.
  Preserve those limits and do not claim that a permitted cell adds unsupported
  native-depth behaviour.

## Migration Plan

No persistent document migration is intended. Existing imported or stored
values remain intact; availability is evaluated from the active document.
