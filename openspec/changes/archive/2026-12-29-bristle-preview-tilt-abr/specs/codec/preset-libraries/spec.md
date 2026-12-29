## ADDED Requirements

### Requirement: ABR bristle tips

The `.abr` decoder SHALL read bristle (`dBrush`) tips into presets that keep the
whole descriptor and expose the shape code, Bristles, Length, Thickness, and
Stiffness as percentages clamped to Photoshop's ranges. It SHALL accept percent
units and bare fractions. A tip with an unknown shape or a missing setting SHALL
be skipped and reported, and a kept setting that is not applied SHALL be
reported. A native set SHALL round-trip these presets. The key names are not
documented by Adobe, so the evidence SHALL be recorded beside the codec.

#### Scenario: Bristle presets decode [preset_codec_bristle]

- **WHEN** a library holds one bristle brush in percent units and one in bare fractions
- **THEN** both decode in order to the same percentages, and a native set preserves them

#### Scenario: Bristle values clamp [preset_codec_bristle_clamp]

- **WHEN** a bristle tip stores values far above Photoshop's ranges
- **THEN** they read as the range maxima

#### Scenario: Unusable bristle tips are reported [preset_codec_bristle_partial]

- **WHEN** a library holds an unknown shape, a missing setting, an erodible tip, and a bristle tip with clumping
- **THEN** only the last is imported and each of the four is named in the report

#### Scenario: Photoshop CS6 bristle files import [preset_codec_bristle_cs6]

- **WHEN** a bristle brush saved from Photoshop CS6 is imported
- **THEN** its shape and settings match what CS6 shows
