## MODIFIED Requirements

### Requirement: Layer tree projection and paths

The system SHALL address every layer by a path: a `/`-separated sequence of
non-negative decimal indices, each an index into the bottom-first `children`
vector of the node named by the preceding segments, starting from the
document's layer list. The empty string SHALL be invalid. A segment SHALL be `0` or
an ASCII digit from `1` through `9` followed by zero or more ASCII digits.
Empty segments, signs, whitespace, and indices that cannot be represented SHALL
be refused. A path SHALL identify a position in the current tree.

The bridge SHALL project the whole tree as a depth-first, topmost-first row
list with, for each row, its path, depth, name, kind,
visibility, blend mode, opacity, fill, lock flags, color label, clipping flag,
mask presence, adjustment presence, expandability, and child count. Within
each container the projection SHALL walk children from the last index to zero.
It SHALL emit the parent row before descending into that parent's children at
the next depth. Top-level depth is zero, and collapsed groups SHALL retain
their descendants in the projection. A path-based operation on an
out-of-range or malformed path SHALL fail or no-op without panicking
and without changing the document.

#### Scenario: A nested node resolves by path [unit: path_resolve_nested; m39_tree]

- **WHEN** a path `"0/2/1"` is resolved
- **THEN** it names `doc.layers[0].children[2].children[1]` and its depth is 2

#### Scenario: The projection is depth-first and topmost-first [m39_tree]

- **WHEN** the row list of a document whose bottom layer is a group with two children is read
- **THEN** the rows are the group followed by both children, the group's row
  precedes its children, and the topmost node is the first row

#### Scenario: An out-of-range path is refused [unit: path_resolve_rejects]

- **WHEN** a setter is called with a path whose final segment is past the end of its container
- **THEN** the call fails, no history state is added, and the document is unchanged

#### Scenario: Invalid path syntax is refused [layer_path_grammar]

- **WHEN** an operation receives a path with an empty segment, a signed index, whitespace, a non-digit, or a leading zero
- **THEN** it refuses the path and leaves the document unchanged
