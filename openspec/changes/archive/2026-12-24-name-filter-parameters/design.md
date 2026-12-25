# Design

## Context

The catalogue groups multiple values per control. Display labels can repeat or be empty. Stored filters and scripts already depend on ordered slots.

## Goals / Non-Goals

Keep ordered compatibility and give each semantic consumer a stable lookup. Rendering algorithms, document state and file formats remain unchanged.

## Decisions

Store a machine key directly on each FilterParam. Resolve spans by accumulating the existing control widths, including RGB and placement. Mirror keys through the descriptor to Qt. Decode variable-length records separately using named fields because their lengths depend on user input.

## Risks / Trade-offs

Linear lookup runs during filter setup. This avoids a second index table. A missing key could select an unintended fallback, so test all keys for uniqueness and round-trip every component. Keep existing default and resource tests.
