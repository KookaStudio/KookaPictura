# Design

## Context

The pre-OpenSpec work is retroactively archived. The numbered briefs predate that structure, and several still carry useful observations and research. The active panel-column spec delegates menu membership to the old menu brief. The Layers panel already specifies path-based projection, while the brief supplies the precise grammar and traversal rules.

## Decisions

- Place the original briefs alongside their earliest directly relevant OpenSpec changes. Use `milestone-brief.md` within each archive and `panel-menu-research.md` for the separate menu study. Mark each copy as historical. Keep original section headings so evidence citations can retain their anchors. This keeps benchmark numbers, earlier assumptions, and source confidence available.
- Use the existing panel-column requirement for the fixed menu baseline. Spell out ordered rows, grouping, and submenus. Panel-specific capabilities continue to define rows they own, including dynamic Actions entries and the adjustment catalogue. Leave old implementation-status flags and the research confidence notes in the archive.
- Use the existing Layers panel projection requirement for the path grammar and tree traversal. The renderer already rejects malformed segments and projects the whole tree in topmost-first order. The documentation gives the same contract an active home.
- Point live source commentary and glossary terms at active requirements where those cover the subject. Historical citations point to the moved brief. Preserve measured observations and applicable research distinctions from the briefs.

## Migration plan

1. Archive the numbered briefs alongside their corresponding changes and repair citations.
2. Sync the two requirement deltas to the current specs.
3. Check that the existing test cases cover the preserved behavior and use the manual reviewer checklist for documentation correspondence.
