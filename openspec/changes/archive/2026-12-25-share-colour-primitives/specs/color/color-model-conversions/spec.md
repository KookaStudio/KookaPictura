# Spec Delta

## ADDED Requirements

### Requirement: Engine operations can select a Lab reference white

The shared unit sRGB to Lab conversion and its inverse SHALL accept an explicit D50 or D65 white point. Existing Lab readouts SHALL retain D50. Match Color SHALL use D65 for both statistics and transfer.

#### Scenario: Saturated red distinguishes the two whites [lab_reference_white]
- **WHEN** unit red is converted using each white and inverted using the same white
- **THEN** D50 rounds to Lab (54, 81, 70), D65 rounds to (53, 80, 67), and each returns red within one byte level per channel

#### Scenario: Match Color retains its statistics [match_color_d65]
- **WHEN** Match Color computes statistics for opaque red and applies a fixed transfer between coloured samples
- **THEN** the red mean equals D65 Lab and the output bytes equal the existing D65 transfer result

### Requirement: Engine operations share cylindrical colour conversions

The engine SHALL expose RGB conversions to and from HSL and HSV with hue in degrees and other components in the unit interval. Grey inputs SHALL produce zero hue and saturation.

#### Scenario: Hue and brightness retain their model semantics [cylindrical_models]
- **WHEN** magenta and mid-grey are converted to both models and back
- **THEN** magenta has hue 300°, lightness 0.5 and value 1, grey has zero hue and saturation, and both round-trip to the original bytes

### Requirement: Rec.601 luma preserves the input sample scale

Shared Rec.601 luma SHALL weight encoded RGB by 0.299, 0.587 and 0.114 respectively. Floating results SHALL retain the input scale without quantization. Byte output SHALL round the computed double-precision luma to nearest with halves up and clamp to 0 through 255.

#### Scenario: Luma rounds only for byte output [rec601_sample_scale]
- **WHEN** red is evaluated on unit and byte scales
- **THEN** floating results are approximately 0.299 and 76.245 respectively and the byte result is 76
