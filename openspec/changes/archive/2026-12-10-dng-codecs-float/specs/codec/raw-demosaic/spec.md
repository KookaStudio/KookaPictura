## MODIFIED Requirements

### Requirement: Invalid patterns and oversize outputs are refused

A CFA pattern without a reduction that misses red, green or blue SHALL fail
with `PsdError::Invalid`. So SHALL a pattern with a reduction that misses one
of its planes or indexes past them. The `width · height · 6` byte output
SHALL be checked against `ImageBudget` before it is allocated, and fail with
`PsdError::Invalid` when it does not fit.

#### Scenario: Refused inputs [demosaic_refused]

- **WHEN** a plane with a red-green-only pattern is demosaiced, a four-colour pattern whose reduction has three columns is demosaiced, and a valid plane is demosaiced under a budget smaller than its output
- **THEN** each fails with `PsdError::Invalid`

## ADDED Requirements

### Requirement: An N-colour CFA is projected to camera RGB

When `CfaPattern.reduction` is present, `demosaic` SHALL fill every
pixel's N colours by the bilinear method's same-colour window mean, keeping
its own sampled colour. Each output channel SHALL then be
`Σ_c reduction[c][channel] · value_c`, rounded and clamped to 0–65535. AHD
and the X-Trans method SHALL NOT apply to such a pattern, whatever method is
asked for.

#### Scenario: Flat CMYG field [demosaic_cmyg_flat]

- **WHEN** a plane mosaiced from one constant four-colour value under a 2 × 2 CMYG pattern with a reduction is demosaiced with AHD
- **THEN** every output pixel equals the reduction applied to that value, rounded and clamped
