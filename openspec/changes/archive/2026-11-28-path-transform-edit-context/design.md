## Context

The command catalogue declares raster and vector transform actions as separate families. The vector handlers already use the path transaction and its independent selection. Edit > Free Transform owns Ctrl+T and currently resolves only a layer.

## Decisions

- The displayed Edit > Transform group uses the existing canonical actions and changes its title based on the tool controller's current path context. Existing explicit command IDs retain their routing. The extra catalogue submenus are hidden from the menu bar to avoid duplicate groups.
- A Path Selection component selection uses that subset and preserves unselected components. Direct Selection anchors take the Points context, which supports the existing Points Again command. Pen or Freeform Pen with a nonempty active path row can target the whole path without a component pick. Empty/no path focus leaves the raster context.
- Separate context from admission. A picked locked layer path remains visually a path target but cannot start or repeat a transform. A Work or saved path is independent of the selected raster layer's lock. Mode handlers must never fall back to pixels when a path target is present but unavailable.
- Free Transform Path enters the existing free path mode. The submenu uses existing path modes and path repeat. The screenshot's split controls and exact rotations and flips show as disabled in path context. Raster-only Content-Aware Scale and Puppet Warp are unavailable there. Preserve the raster menu and its bindings when path focus clears.
- Use actual menu actions and a window-delivered shortcut in the Qt regression. The runtime check is deferred to the authorized Mac slot.

## Risks

Context must refresh when the Edit menu opens and when focus or the active path changes, otherwise QAction state can block a shortcut before the handler receives it. Tests must positively confirm the Background is locked so a synthetic unlocked layer cannot mask the bug. Exercise shortcuts immediately after target changes without opening Edit, and attempt both the canonical action and shortcut on a locked attached path while checking geometry, pixels and history.
