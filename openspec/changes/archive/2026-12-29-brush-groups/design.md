# Design: brush-groups

- **A group is a name on its brushes.** It is stored where an imported file's name
  already is. A group therefore exists while it holds a brush: New Brush Group…
  needs a selection, and a group disappears with its last brush. A catalog of
  empty groups would need its own storage next to the library.
- **Order is library order.** Moving a group sorts the library by group. The
  default families lead only while the first brush of the family has no stored
  group, so moving or renaming a group first stores the family names.
- **Names are unique**, ignoring case. Two groups with one name would merge, and
  nothing could separate them again.
- **Dropping a group on another gives it that place**, which is also what Move
  Group Up and Move Group Down do with the neighbor.
