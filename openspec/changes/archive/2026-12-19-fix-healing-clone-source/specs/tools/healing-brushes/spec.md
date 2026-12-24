## ADDED Requirements

### Requirement: Independent Healing Brush Clone Source documents

Each sampled Clone Source slot SHALL retain the open document in which its sample point was set with Healing Brush or Clone Stamp. Healing Brush SHALL resolve the selected slot independently and refuse a slot whose document closed or was replaced without changing pixels or history.

#### Scenario: Switch between sampled documents [healing_slot_documents]
- **WHEN** the user samples different open documents into two slots and selects each slot to heal a third document
- **THEN** each slot supplies its own document's texture, and closing either donor leaves the other slot available

### Requirement: Clone Source transforms on explicit Healing Brush donors

A sampled Healing Brush stroke SHALL apply the slot's scale, rotation, and flip to a donor from the Current And Below scope, the All Layers scope, or another open document using the same coordinate mapping as a sampled current-layer stroke.

#### Scenario: Transform a separate donor surface [healing_donor_transform]
- **WHEN** a sampled stroke repairs an area with an asymmetric donor surface and a scale, rotation, or flip
- **THEN** the repaired texture follows the transformed donor coordinates
