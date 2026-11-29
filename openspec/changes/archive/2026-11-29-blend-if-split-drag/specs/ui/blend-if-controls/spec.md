# Blend If pointer drag

## ADDED Requirements

### Requirement: Drag split Blend If pointers independently

Both Blend If sliders SHALL allow either half of a separated black or white pointer to move independently on an ordinary drag. At press time, halves within three logical pixels SHALL move together on an ordinary drag, preserving their numeric separation. Alt SHALL select an individual half even at the same position. A drag SHALL retain its selected behavior until release. Endpoints SHALL stay ordered. When hits on black and white pointers have equal distance to their offset hit centers, the nearer actual anchor SHALL win; if actual anchor distances also tie, a press above y=24 SHALL select black and a press at or below y=24 SHALL select white. Ties between halves of the same pointer SHALL retain the existing behavior.

#### Scenario: Overlapping black and white hit targets [bif_overlap]

- **WHEN** black and white hit centers are equally distant from a press
- **THEN** the closer actual anchor selects its pointer; if the anchor distances also tie, a press above y=24 selects black and a press at or below y=24 selects white, including with Alt

#### Scenario: Refine and reunite a split pointer [bif_refine_split]

- **WHEN** the user drags either half of a separated pointer, brings the halves close, and drags again
- **THEN** independent drags keep the opposite endpoint fixed, reversal before release remains independent, the next ordinary drag moves both halves together, and Alt can split them again
