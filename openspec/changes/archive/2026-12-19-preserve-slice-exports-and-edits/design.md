## Context

The export writer receives stable resolved-slice numbers. The editor stores one optimization record per pane and independent slice or linked group.

## Decisions

- Allocate and deduplicate paths across the full resolved export before keeping selected records. Preflight every output path and ask once to replace existing files.
- Route each control to its corresponding field. Explicit presets and repopulation may replace whole settings.
- Apply palette operations to each selected indexed optimization record once. Quantize using the record's own source bounds and keep edited packed pixels tied to those bounds.
