# Design

## Context

`PanelColumn::resolveIconicDrop` resolves a compact-strip drop in four ordered
rules: a hit on an icon, an inter-group divider, a group container, and the
strip ends. Rule 1 sets `tabIndex = indexOfPanel(entry.name)`, so an icon hit
can only target an existing icon. Rule 3 resolves `OnStrip` with a flat strip
index; below a group's last icon that index belongs to the next group, so the
panel is prepended there instead of appended to the group above. The inter-group
gap and the strip ends fall through to the boundary rules.

`PanelGroup::tabInsertionIndexAt` already returns `bar->count()` for a point
past the last tab, so the tabbed path has an end-of-bar insertion. The compact
strip needs the same end-of-group target.

## Goals / Non-Goals

**Goals:**
- A reachable append target below a compact group's last icon, for the last and
  non-last group.
- A same-group append that lands at the end, not one slot early.
- Keep the gap, the top, and the bottom of the strip as new-group boundaries.
- Keep the drawn indicator on the committed append position.

**Non-Goals:**
- Changing whole-group drags; they keep the boundary grammar.
- Changing the tabbed (expanded) insertion rules, beyond the shared commit
  fix.

## Decisions

- **The end zone is the lower half of the group's last icon plus the container
  under it.** This mirrors the tab bar, where the right half of the last tab
  appends. Rule 1 falls into the append target when the hit icon is the last of
  its group and the pointer is below the button's vertical centre. Rule 3 does
  the same for the 2 px button edge and the container margin below it, which
  rule 1 does not claim. The append target is `DropKind::IntoGroup` with
  `onTabBar`, `tabIndex = titleCountForTest()`, and `stripIndex` set to the flat
  index just after the group's last icon, so the indicator draws there.

- **Boundary rules stay in front.** Rule 2 (divider) runs before rule 3, and
  rule 4 (strip ends) still owns everything outside a group container. The gap
  and the area below the bottom group therefore keep creating a new group; only
  the end zone inside a container appends.

- **Fix the commit order, not a new flag.** `applyPanelDrop` clamped
  `target.tabIndex` to the post-removal tab count and then subtracted one for a
  same-group move. An append at `titleCount` became `count - 2`. Subtract the
  source shift first, then clamp. Cross-group appends are unchanged, and the
  tabbed same-group append is fixed by the same reorder.

- **Move the compact resolver next to the compact builder.** `resolveIconicDrop`
  and `stripInsertionIndexAt` move from `panel_column_drag.cpp` to
  `panel_column_iconic.cpp`, the file that owns the strip. The move is pure and
  keeps `panel_column_drag.cpp` under the code LOC cap.
