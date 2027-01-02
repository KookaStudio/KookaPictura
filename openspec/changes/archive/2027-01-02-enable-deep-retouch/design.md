# Design

## Context

The working channels can be bytes even when retained native planes supply the compositor. Simply removing the depth check can leave the rendered image unchanged.

## Goals / Non-Goals

Support the existing approximate focus and smudge algorithms on native RGB and grayscale planes. Keep byte-only layers and unrelated tool restrictions unchanged. No Adobe kernel parity claim.

## Decisions

Use the native fill ownership decision. Reject incomplete colour stores. Read native samples directly, since the float unit conversion clips HDR. Accumulate in double precision and narrow only for the working mirror. Sample a stable neighbourhood for focus and carry a local patch between smudge dabs. Extend the existing tile undo path to native float planes. Apply selection coverage before writing.

## Risks / Trade-offs

Native changes can leave every byte unchanged. Include native dirty bounds and test cancellation in that case. Sample All Layers uses the renderer's floating-point region canvas for native targets. Smudge renders the pickup region after each dab to preserve layer order and partial transparency.
