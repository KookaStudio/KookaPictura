## ADDED Requirements

### Requirement: The mismatch check compares a Gray profile with the working Gray

The profile probe the open warnings use SHALL NOT report a mismatch for a Gray
profile equal to the working Gray, and SHALL report one for any other Gray
profile. Profiles are equal when their ICC bytes are equal once the header's
date and profile-ID fields are ignored. RGB and CMYK profiles keep their
existing comparison.

#### Scenario: A Gray file in the working Gray is not a mismatch [probe_gray_match]

- **WHEN** a Grayscale PSD tagged with the working Gray is probed
- **THEN** the probe does not report a mismatch, so no warning is shown

#### Scenario: A Gray file in another Gray profile is a mismatch [probe_gray_mismatch]

- **WHEN** a Grayscale PSD tagged Gray Gamma 1.8 is probed while the working Gray is Gray Gamma 2.2
- **THEN** the probe reports a mismatch naming Gray Gamma 1.8
