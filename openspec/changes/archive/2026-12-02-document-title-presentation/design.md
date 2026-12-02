## Context

The fixed 200-pixel elision in `documentTabText` happens before Qt allocates tab space. `fullLabel` already composes document name, zoom, mode/depth, ordinal and watermark; the anchor name is currently appended separately to window headers, with an em dash. Main and native floating window metadata do not carry the full description. Qt and the compositor own desktop thumbnail rendering.

## Goals / Non-Goals

- Use one document description for tabs, floating/tiled headers, and main/native window titles: `<name> @ <zoom>% (<layer>, <mode>/<depth>)` with ` *` for dirty documents. Omit the layer and comma when there is no anchor; preserve loading and empty workspace behavior.
- Retain proof, document ordinals, watermark and read-only indicators in their existing relevant contexts.
- Supply application display name and desktop-file identity to Qt. Do not draw or imitate a desktop thumbnail.
- Keep full tab text and tooltip; use space-aware document-tab rendering only, retaining the close button and many-tab navigation. Do not alter unrelated tab bars.

## Decisions

Build the layer portion into the shared full label using the existing per-document anchor lookup. Construct each label from its own `DocWindow` canvas so multiple views retain their individual zooms. Reuse that description rather than duplicating formatting in each title surface. Set native floating window title alongside its custom header and refresh the main title on zoom, layer, document, dirty, and proof changes. Qt's native metadata can be asserted in Qt tests; compositor-specific thumbnail formatting remains a manual platform smoke check.

Remove the fixed pre-elision. Qt’s built-in tab overflow scrolls only to tab boundaries and cannot reliably traverse one oversized tab. Replace the document-only QTabWidget host with a small QWidget adapter owning a QStackedWidget and a QTabBar inside a horizontal QScrollArea; use its public scroll bar for pixel scrolling. The adapter exposes the registry’s existing tab/page operations, keeps tab moves and pages in the same order, suppresses transient page-stack currentChanged signals during reorder/removal, and forwards the settled selection. Keep the active tab at its full intrinsic size; give inactive tabs the remaining space and elide them when needed. Scroll the active tab into view on activation as far as possible. Preserve dirty markers, close controls, tab accessibility, drag/tear-out and the empty-workspace drop zone. Migrate document-only QTabWidget consumers, self-test and Qt test lookups to the adapter or QWidget interface and update the document canvas theme selector; retain their assertions. Verify reordered tab pages and tear-out/docking while the strip is scrolled. Unrelated tab widgets stay unchanged. Test both stored full text and what the style receives when painting wide versus constrained tabs; a test that only inspects `tabText()` cannot prove what is painted.

## Risks / Trade-offs

Tab layout and OS taskbar display vary by Qt style and compositor. Use geometry- and style-level checks and defer XCB and Wayland desktop thumbnail inspection to the manual reviewer checklist, rather than asserting desktop-specific thumbnail arrangement. Label helper consumers such as Window-menu names and tests need review so ordinals and loading remain intact.
