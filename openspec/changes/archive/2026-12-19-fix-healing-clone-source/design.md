# Design

## Context

The Clone Source options already own the five sample points and their transforms. The Healing handler keeps one document pointer across those slots. The paint engine receives the transform and the donor image separately.

## Goals

- Keep the live donor document identity with each sampled slot.
- Use the existing stamp transform and Poisson solve for explicit donor images.

## Decisions

Alt-click in either tool updates the shared slot's guarded view reference and document generation with its coordinates. Healing checks them at stroke start. Session cancellation invalidates slots associated with the cancelling view. The document association is runtime state.

Use the inverse stamp transform for explicit donors. Convert the destination anchor and source offset to the healing window coordinate system before mapping each donor sample. Repeating patterns keep their existing sampling path.

## Risks

An overlay rendered from the destination would misrepresent a different document's donor. Hide that overlay when the selected Healing source belongs to a different view.
