## ADDED Requirements

### Requirement: Style presets carry Blending Options

The codec SHALL read and write a style's `blendOptions` descriptor alongside
its `Lefx` effects in `.asl` libraries and in native style presets. The
`blendOptions` descriptor SHALL be preserved verbatim, including unknown keys,
and a style SHALL be allowed to carry only effects, only Blending Options, or
both. Native style presets SHALL write a `Styl` wrapper descriptor with
optional `Lefx` and `blendOptions` items, and SHALL continue to decode legacy
effects-only native style descriptors.

#### Scenario: ASL blendOptions round-trip [asl_blend_options_round_trip]

- **WHEN** an `.asl` style record carries `Lefx` and a `blendOptions` object with mode, opacity, fill, knockout, Blend If ranges, channel restrictions and an unknown key, and is decoded and written back
- **THEN** the decoded payload holds both descriptors, the unknown key survives, and the re-encoded `.asl` decodes to the same descriptors

#### Scenario: An ASL style may carry only Blending Options [asl_blend_options_only]

- **WHEN** an `.asl` style record carries `blendOptions` with no `Lefx`
- **THEN** the style decodes with no effects and the Blending Options descriptor

#### Scenario: Native style presets carry Blending Options [native_style_blend_round_trip]

- **WHEN** a native style preset with effects and `blendOptions` is encoded and decoded
- **THEN** both descriptors are equal, and a legacy effects-only native style payload still decodes with no Blending Options
