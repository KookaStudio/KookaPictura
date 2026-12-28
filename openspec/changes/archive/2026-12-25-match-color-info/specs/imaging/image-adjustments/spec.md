## ADDED Requirements

### Requirement: Match Color canvas feedback

The Match Color command SHALL temporarily use the Eyedropper cursor on the target canvas, display the sampled composite in Info using the existing readout settings, and release the sampler when the dialog finishes. Sampling SHALL leave the active tool and document history unchanged.

#### Scenario: Inspect a target pixel

- **WHEN** the user moves over or clicks the target image during Match Color
- **THEN** the canvas shows the Eyedropper and Info follows the sampled pixel without editing the image

#### Scenario: Adjust a sampled pixel

- **WHEN** the user changes Neutralize or toggles Preview after sampling
- **THEN** Info reflects the visible result at that pixel without another canvas move

#### Scenario: Finish sampling

- **WHEN** the user cancels or accepts Match Color
- **THEN** the active tool resumes ordinary canvas handling and Info reflects the restored or committed image

#### Scenario: Preserve an open color dialog

- **WHEN** Replace Color or Color Range is open
- **THEN** Match Color SHALL remain unavailable until the other dialog closes, preserving its pending edits and canvas sampling
