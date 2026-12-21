## ADDED Requirements

### Requirement: High-depth extra channels round-trip through PSD and PSB

`pictura-codec` SHALL read 16-bit document extra channels as native `u16`
samples and 32-bit document extra channels as native `f32` samples, narrow
them into the 8-bit working `Channel` plane, and retain the native samples for
re-emission. Writing SHALL emit the document extra channels at the document
header depth, using the retained native samples when they narrow to the current
working plane (including edited native samples written by selection/channel
operations) and widening the working plane otherwise. The same round-trip
SHALL hold for both PSD and PSB containers.

#### Scenario: 16-bit extra channel round-trips exactly [hdc_psd16_roundtrip]
- **WHEN** a 16-bit PSD with a document extra channel holding values that are
  not multiples of 257 is read and written
- **THEN** the output declares depth 16 and the extra-channel bytes equal the
  source bytes exactly

#### Scenario: 32-bit extra channel round-trips exactly [hdc_psd32_roundtrip]
- **WHEN** a 32-bit PSD with a document extra channel holding fractional float
  values is read and written
- **THEN** the output declares depth 32 and the extra-channel bytes equal the
  source bytes exactly

#### Scenario: Edited 16-bit extra channel re-emits fractional samples [hdc_psd16_edit]
- **WHEN** a 16-bit extra channel is edited through the native channel helper
  and the document is written
- **THEN** the output extra plane contains the edited native `u16` samples, not
  the 8-bit widening

#### Scenario: PSB round-trips high-depth extra channels [hdc_psb_roundtrip]
- **WHEN** a 16-bit PSB with a document extra channel is written and read back
- **THEN** the native extra-channel bytes and header depth are unchanged

#### Scenario: psd-tools reads the native extra channel [hdc_psd_tools]
- **WHEN** a written 16-bit or 32-bit file with an extra channel is opened by
  `psd-tools`
- **THEN** the header channel count and depth match and `psd-tools`' decompressed
  extra-channel bytes equal the native samples

#### Scenario: Oracle self-skips without psd-tools [hdc_oracle_skip]
- **WHEN** `psd-tools` is not available
- **THEN** the oracle reports a skip and the test suite passes
