# codec/preset-libraries Delta

## ADDED Requirements

### Requirement: Native sets compress sampled brush tips

A native brush set SHALL store sampled tip pixels losslessly compressed. It SHALL
still read sets that hold raw tip pixels. Reading and writing SHALL limit the
total uncompressed tip pixels of a set, and reading SHALL check that limit before
it allocates.

#### Scenario: Compressed and raw tips read back equal [preset_codec_tip_compressed]

- **WHEN** a sampled brush is saved to a native set and read back, and a set with raw tip pixels is read
- **THEN** both yield the original pixels and settings, and the saved set is smaller than the raw pixels

#### Scenario: Bad compressed tips are rejected [preset_codec_tip_bounds]

- **WHEN** a set declares a tip whose data is invalid, does not match its size, or exceeds the limit
- **THEN** reading fails with a diagnostic and does not allocate the declared size
