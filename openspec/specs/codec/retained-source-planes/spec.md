# codec/retained-source-planes Specification

## Purpose

Keep PSD and PSB save results independent of stale or absent cache hints when the codec chooses between retained source planes and working pixels.

## Requirements

### Requirement: Retained plane selection is independent of cache history

Saving a composite or layer SHALL produce the same source-plane decision as comparing compatible retained samples with current working pixels under the active mode, depth, geometry and conversion settings. A cache hit SHALL be valid only for the corresponding source and working data. A cache miss alone SHALL NOT establish that pixels changed.

#### Scenario: Equivalent working data in new storage [source_equal]
- **WHEN** a Lab or CMYK source has multiple possible encodings for its working pixels and identical working bytes are copied into new storage
- **THEN** the save preserves the matching original color samples for the composite and layer

#### Scenario: Stale CMYK evidence [source_stale]
- **WHEN** recorded CMYK layer identities still match but the retained plates or conversion profile no longer produce the current RGB
- **THEN** the saved layer uses the same encoding as a fresh comparison under the active profile

#### Scenario: Incompatible native layer [source_native]
- **WHEN** a 16-bit or 32-bit layer moves or its working channel changes while another compatible layer stays untouched
- **THEN** the affected channel is widened from current bytes and untouched matching channels keep their native samples

#### Scenario: Mode eligibility changes [source_mode]
- **WHEN** an Indexed, Bitmap, Duotone or legacy Multichannel source first matches its working pixels and then loses eligibility through an edit
- **THEN** the first save preserves the original mode and planes and the second uses the established working-mode fallback
