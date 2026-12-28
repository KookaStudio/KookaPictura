## ADDED Requirements

### Requirement: Basic tracks show what each control does

The slider tracks on the Pictura Raw Basic tab SHALL use these treatments, for
a filter and for a raw file: Temperature from dark blue to yellow; Tint from
vivid green to vivid magenta; Exposure, Shadows and Blacks from black to white;
Highlights and Whites from mid gray to white; Contrast and Clarity plain dark
gray up to the middle, then black and white dashes that strengthen toward the
end; Vibrance and Saturation mid gray up to the middle, then the full hue
spectrum. The colours SHALL NOT change with the slider's value, and both ends of
every track SHALL differ from the panel background in every theme.

#### Scenario: Colour and tone tracks [raw_dialog_basic_track_colours]

- **WHEN** the Basic tab is shown for a filter or for a raw file
- **THEN** the Temperature, Tint, Exposure, Shadows, Blacks, Highlights and Whites tracks start and end in their stated colours

#### Scenario: Contrast and Clarity end in dashes [raw_dialog_dashed_tracks]

- **WHEN** the Contrast and Clarity tracks are drawn
- **THEN** the left half is plain dark gray and the right half has alternating black and white dashes that are faint near the middle and full strength at the end

#### Scenario: Vibrance and Saturation end in the spectrum [raw_dialog_spectrum_tracks]

- **WHEN** the Vibrance and Saturation tracks are drawn
- **THEN** the left half is mid gray and the right half passes through red, yellow, green, cyan, blue and magenta

#### Scenario: Values do not tint the tracks [raw_dialog_untinted_tracks]

- **WHEN** a Basic slider moves from its minimum to its maximum
- **THEN** the track colours away from the pointer stay the same

#### Scenario: Tracks stand out from the panel [raw_dialog_tracks_against_panel]

- **WHEN** the Basic tab is shown in each theme family
- **THEN** the start and end of every track differ from the panel background
