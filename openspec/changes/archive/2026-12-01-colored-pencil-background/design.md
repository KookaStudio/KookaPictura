# Design

## Context

The catalogue exposes width, pressure, paper brightness and seed, while `build_colored_pencil` hardcodes white. The engine already takes RGB. Filter previews and commits have synchronous and worker paths; gallery stacks and Smart Filters persist and resolve parameters. See the proposal and delta for behavior.

## Goals / Non-Goals

**Goals:** Preserve a single captured color across all execution and persistence paths, including old records.

**Non-Goals:** Changing the rendering algorithm, other Artistic filters, or adding a color control.

## Decisions

- Capture the application-wide background swatch (ColorState background), not the document Background layer, when a new direct or gallery session begins; carry that RGB as filter data through preview and commit. A fresh gallery session may restore lastStack's controls and ordering, but must replace the paper color of each restored Colored Pencil effect with the newly captured swatch. Effects added during that session use the same capture. Editing an existing Smart Filter instead retains each stored color; legacy entries remain white. Sampling in workers or on replay would break reproducibility.
- Direct Colored Pencil parameters retain width, pressure, paper brightness and seed in their existing four slots; an extended form appends three RGB byte values (0–255). Empty and four-slot direct inputs resolve to white. The RGB is hidden filter data, not controls. Reject partial RGB forms and out-of-range or non-finite RGB values rather than guessing.
- Gallery stacks already store a flat kinds list and concatenated parameter list. Give extended Colored Pencil entries a reserved internal kind `colored-pencil-rgb` with exactly seven slots (the original four followed by RGB); retain `colored-pencil` with exactly four slots and white paper. Both kinds resolve to the same Colored Pencil filter and UI entry. New gallery effects serialize with the extended kind; old stored kinds and parameters decode unchanged, including when old and new entries occur together. Do not infer a variant from remaining list length. Keep this storage tag out of public controls and user-facing names. All stack readers, including scaled preview, worker resolution, Smart Filter edit, saved documents, repeat and actions, must interpret the tag and preserve entry boundaries. Reject malformed or incomplete stacks. A legacy effect retained during Smart Filter editing remains legacy or is explicitly upgraded with white, never the current swatch.
- Separate the stored parameters from visible control values: changing a slider or selecting an effect must preserve its hidden RGB. Keep a distinction between new applications and replay/edit paths, and retain the existing public controls, defaults and order.

## Risks / Trade-offs

- [UI and stored parameter arity can be conflated] → Keep the four-control UI separate from the tagged gallery wire arities; cover legacy and extended entries in mixed stacks at mapping, preview, persistence and edit boundaries.
- [A late or repeated state lookup causes inconsistent jobs] → Bind color before dispatch and test a background change between preview and commit.
- [Old readers may not understand new stored parameters] → Preserve old input handling; forward compatibility with older application versions is not promised.

## Migration Plan

Existing entries without a color resolve to white with no data rewrite. Newly recorded entries include the captured color. Rollback to an older version may lose or reject extended data; preserve a copy of documents/actions before rollback.
