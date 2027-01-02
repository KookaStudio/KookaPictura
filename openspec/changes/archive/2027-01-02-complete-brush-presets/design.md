## Context

BRU-006 and P-TOOL-79 describe the target. Adobe documents [preset selection](https://helpx.adobe.com/photoshop/desktop/apply-painting-techniques/brushes-presets/get-started-with-brush-presets.html) and [library management](https://helpx.adobe.com/photoshop/desktop/apply-painting-techniques/brushes-presets/manage-presets-with-the-preset-manager.html). The [public ABR analysis](https://raw.githubusercontent.com/darkly-art/darkly/dev/docs/brush/abr-format.md) informs legacy field order and tagged sections. Modern keys and curve semantics are incomplete.

## Goals / Non-Goals

Share existing picker and PresetStore behavior, support exchanging brush lists, and retain unknown descriptor fields. No Adobe assets or verified Photoshop interoperability claims.

## Decisions

Use the existing dock system and reuse picker mutation and selection logic. Keep computed and media settings as descriptors so selection can use the engine directly. Bound legacy reads by record size and share sampled decoding. Write tagged sections with deterministic identifiers and preserve native library saving.

## Risks / Trade-offs

ABR export is best effort. Recognized embedded pattern records follow each referencing brush by ID through native files and ABR re-export. The paint engine supports generated texture tiles only, so the import warns when a linked tile cannot be painted. Other readers may ignore unknown settings. Native files remain the fallback for application data. Synthetic fixtures check internal behavior, with independent Photoshop acceptance left unverified.
