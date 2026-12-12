## ADDED Requirements

### Requirement: The Type tool's text move snaps both type boxes

While the Type tool drags live text, the box round the rendered characters (the
ink box) and the dashed type box drawn round the text SHALL move together, and
each SHALL snap. A box snaps to Smart Guides when they are shown, and to the
View > Snap To targets while View > Snap is on. On each axis, a Smart Guide and
a Snap To target SHALL compete as they do for the Move tool. Between the two
boxes, the box needing the smaller adjustment SHALL win, and the ink box SHALL
win a tie. A dashed box with no area SHALL take no part. The edited layer
SHALL NOT be a target.

#### Scenario: Smart Guides snap the dashed box [sg_type_dashed_box]

- **WHEN** a paragraph type box much larger than its text is dragged with the Type tool, so that the dashed box's centre is two pixels short of the document centre and the ink box's centre is far from it
- **THEN** guides are drawn at the document centre and the dashed box's centre lands on the document centre

#### Scenario: A shown guide snaps the dashed box [snap_type_dashed_box]

- **WHEN** Smart Guides are hidden, a vertical guide is shown, and a paragraph type box is dragged with the Type tool so its dashed right edge is three pixels short of the guide
- **THEN** the dashed box's right edge lands on the guide

#### Scenario: A shown guide still snaps the ink box [snap_type_ink_box]

- **WHEN** Smart Guides are hidden, a vertical guide is shown, and a paragraph type box much wider than its text is dragged with the Type tool so the ink box's right edge is two pixels short of the guide and both dashed edges are out of reach
- **THEN** the ink box's right edge lands on the guide

#### Scenario: The nearer box wins, the ink box on a tie [snap_type_nearest]

- **WHEN** the two-box snap is given an ink box three pixels from a target and a dashed box one pixel from another target on the same axis, and then both boxes two pixels from a target
- **THEN** the dashed box's adjustment is applied in the first case, and the ink box's in the second
