# Design

The document registry already funnels every activation (tab click, float or
tile activation, Window menu, `Ctrl+Tab`) through `onActiveWindowChanged`.
It now also calls `syncDocumentFocus`, which sets a `documentFocus` property on
the main tab strip (true while the active window is a tab), on each floating
window's header title and tab strip (true for the float hosting the active
window), and on each tile header (true for the active pane). Host moves call it
too, because a window can change host while staying active.

The theme does the drawing, so every theme gets it: unselected tabs and header
titles without focus use weight 400 and `${content-disabled}`; the focused
label keeps the existing bold `${content}`. A header title is repolished when
its property changes and re-elides on `FontChange`, because the weight changes
the width it needs. A tab bar is never repolished: that resets the widget font
the main strip measures and elides its inactive tabs with. Instead each
document tab bar paints its current tab without `State_Selected` while it does
not hold the focused document (`paintTabAsSelected`), so the `:!selected` rule
greys it. Tab sizes stay those of a selected tab, so the bold label fits when
focus comes back.

The floating window's tab widget uses `setTabBarAutoHide(true)`: the strip
hides with one tab and returns with a second. The header keeps docking,
closing and its menu, so a single-document float loses no control.
