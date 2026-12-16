## ADDED Requirements

### Requirement: Record and replay Puppet Warp in Actions
Applying a changed Puppet Warp session while an action records SHALL append one `edit.puppet.warp` step whose app-native parameters carry a format version, Mode, Density, Expansion in pixels, and every pin's rest point, target point, manual angle or Auto, and ordinal in depth order. Pin points SHALL be stored relative to the target's bounds. Cancel, refusal, and identity SHALL record nothing. Playback with the step's modal control off SHALL apply the recorded mesh to the current eligible target without opening the workspace, as one undoable edit. Playback with the modal control on SHALL open the workspace seeded with the recorded pins and options; Apply SHALL continue playback with the confirmed values and Cancel SHALL stop it. A step that cannot apply because no eligible target exists, its parameters are malformed or of an unknown version, its pins do not fit the target mesh, or its result is identity SHALL fail with a named reason and leave pixels, geometry, Smart Filters, and history untouched.

#### Scenario: Record an applied mesh [puppet-action-record]
- **WHEN** the user applies a changed Puppet Warp session while recording, then cancels a second session
- **THEN** exactly one step is appended and it carries the options and the pins relative to the target bounds

#### Scenario: Replay a recorded mesh without UI [puppet-action-replay]
- **WHEN** a recorded step plays with its modal control off on the same document state
- **THEN** the result matches the interactively applied deformation and one history entry is added

#### Scenario: Replay on a differently sized target [puppet-action-relative]
- **WHEN** a recorded step plays on a target whose bounds differ from the recording target
- **THEN** each pin maps to the same fraction of the new bounds

#### Scenario: Replay with the modal control on [puppet-action-modal]
- **WHEN** a recorded step plays with its modal control on and the user applies, then plays again and cancels
- **THEN** the workspace opens with the recorded pins and options, Apply commits and returns the confirmed values, and Cancel stops playback without editing the document

#### Scenario: Refuse an unusable step [puppet-action-refuse]
- **WHEN** a step plays with no eligible target, a malformed or newer payload, a pin outside the target mesh, or an identity mesh
- **THEN** playback fails with a named reason and the document and history are unchanged
