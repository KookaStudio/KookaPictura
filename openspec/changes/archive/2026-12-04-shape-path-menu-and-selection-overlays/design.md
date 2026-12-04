## Decisions

- Build the operation rows once and let each tool set its existing command availability. Show Merge below a separator. Use geometrical glyphs drawn with the Qt palette.
- Keep path hit testing, component selection, transforms, and edits scoped to the current target. In layer-target mode, encode the other selected eligible shape outlines for the canvas overlay. Paint their anchors hollow. An explicit Paths row takes priority.
