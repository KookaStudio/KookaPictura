# Design

The document registry already funnels every activation (tab click, float or
tile activation, Window menu, `Ctrl+Tab`) through `onActiveWindowChanged`.
It now also calls `syncDocumentFocus`, which sets a `documentFocus` property on
the main tab strip (true while the active window is a tab), on each floating
window's header title and tab strip (true for the float hosting the active
window), and on each tile header (true for the active pane). Host moves call it
too, because a window can change host while staying active.

The theme does the drawing, so every theme gets it: unselected tabs, the
selected tab of a strip without focus, and header titles without focus use
weight 400 and `${content-disabled}`; the focused label keeps the existing bold
`${content}`. A property change repolishes the widget and sends it a
`StyleChange`, which is what makes a `QTabBar` lay its tabs out again with the
new weight. The header title re-elides on `FontChange`, because the weight
changes the width the label needs.

The floating window's tab widget uses `setTabBarAutoHide(true)`: the strip
hides with one tab and returns with a second. The header keeps docking,
closing and its menu, so a single-document float loses no control.
