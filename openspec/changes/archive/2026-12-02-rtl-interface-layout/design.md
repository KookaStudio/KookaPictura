# Design

## Context

The importer validates and parses TS catalogs, retaining a QLocale, but the installed translator currently discards it. Startup initializes translation before constructing the frame. The canvas wrapper owns the grid, rulers and scrollbars. Numeric formatting already uses the system locale.

## Goals / Non-Goals

Implement direction for the actual selected catalog and protect canvas-space semantics, including bundled Arabic and Hebrew catalogs and locale registration. Type-tool text behavior is separate.

## Decisions

Retain the imported catalog's direction and apply it only after successful installation; otherwise explicitly set the direction of the successful fallback or English. Map bundled Arabic and Hebrew to RTL and German, Finnish, and English to LTR. This avoids inferring direction from a missing file or the unrelated system locale. Keep the existing translator lifetime and restart model. Set the document canvas wrapper and independent Blur Gallery canvas explicitly LTR so Qt does not reverse their layout or scrollbars. Preserve chrome's inherited RTL direction. Isolate inserted LTR data at translated presentation boundaries after auditing dynamic filenames, paths, and measurements, including import/save, batch, export and Merge to HDR using Unicode bidi isolation, without changing stored names or formatted values. Exercise real widgets and startup through Qt Test with small generated TS catalogs, covering fallback and both directions; do not introduce a production test-only direction toggle.

## Risks / Trade-offs

Qt controls and custom layouts can interpret direction differently; tests inspect physical placements and actual pan and pointer mappings, with a manual native-platform smoke check. Bundled Arabic and Hebrew catalogs are shipped and covered by automated checks; their translations are machine-assisted and need native review.
