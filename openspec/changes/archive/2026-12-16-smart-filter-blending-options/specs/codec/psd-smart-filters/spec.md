## ADDED Requirements

### Requirement: Smart-filter blend options round-trip and edit

The codec SHALL read each `filterFXList` entry's `blendOptions` into the typed
`SmartFilter` blend mode and opacity, defaulting to Normal and 100 when the
object, key, or value is missing or malformed. It SHALL author the typed blend
mode and opacity into `blendOptions` when writing a fresh entry, using the
`BlnM` enum vocabulary and a `#Prc` unit float for opacity. The codec SHALL
expose an operation that sets the blend mode and opacity of the smart filter at
an index, rewriting a preserved `SoLd`/`SoLE` entry in place and keeping the
typed view in step; without a preserved block it SHALL change only the typed
view. The operation SHALL preserve unknown keys on the entry and inside
`blendOptions`, SHALL refuse an out-of-range index or `PassThrough` without
mutating the layer, and SHALL preserve an existing entry's blend options when
that entry is re-attached or replaced.

#### Scenario: Blend options round-trip and edit [psf_blend_round_trip]

- **WHEN** `pictura-codec::blend_options_round_trip_and_edit` sets a preserved
  and a typed-only Smart Filter to Multiply at 40%, writes and re-reads them,
  and checks the unknown entry and `blendOptions` keys
- **THEN** the blend mode and opacity survive and the unknown keys survive the
  edit

#### Scenario: Missing or malformed blend options default [psf_blend_defaults]

- **WHEN** `pictura-codec::blend_options_default_when_missing_or_unknown` reads
  entries with no `blendOptions`, an unknown mode code, and a wrong opacity
  type
- **THEN** each reads as Normal at 100%

#### Scenario: Replace and re-attach keep blend options [psf_blend_replace_keeps]

- **WHEN** `pictura-codec::replace_keeps_position_flag_and_blend_options` and
  `pictura-codec::reattach_over_a_preserved_filter_keeps_unmodeled_keys` replace
  or re-attach an entry carrying Multiply at 40%
- **THEN** the typed and preserved blend options stay Multiply at 40%
