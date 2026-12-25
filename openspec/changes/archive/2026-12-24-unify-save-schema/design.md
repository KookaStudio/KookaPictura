# Design

## Context

The export bridge reparses an object already decoded by Qt. The current codec has 20 rows including AVIF and IFF. DCS has no independent suffix alias.

## Goals / Non-Goals

Unify validation before integer narrowing and preserve dialog behavior, replay and storage. Domain state teardown belongs to #1848. Encoder policy and supported formats stay unchanged.

## Decisions

Use CXX shared values with Rust defaults and normalization. Keep JSON conversion at session and recording boundaries so TIFF v1 migration stays compatible. Apply the existing Qt TGA, PICT and target size rules together with the Rust tile limit. Keep copy and single-save controls separate from the session payload and explicitly clear staging on scope exit. Query codec identities in order and derive filter patterns from aliases with a canonical fallback for DCS. Key translated labels by identity so ordering stays independent.

## Risks / Trade-offs

Generated aggregates need explicit default initialization in Qt. Cover defaults, malformed ranges and legacy migration. Catalog tests should compare the displayed count with codec length so missing trailing formats fail.
