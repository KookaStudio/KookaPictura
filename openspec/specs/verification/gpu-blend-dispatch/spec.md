# verification/gpu-blend-dispatch Specification

## Purpose

Catch drift between compositor blend IDs, shader branches and the GPU parity suite on machines without a GPU.

## Requirements

### Requirement: Device-free blend dispatch coverage

With GPU support compiled in, the ordinary test run SHALL compare the compositor shader's explicit scalar and RGB blend branches with the IDs and routes used by Rust without opening a device. Each canonical GPU mode MUST appear exactly once in its expected dispatch. A default branch SHALL never count as coverage.

#### Scenario: Explicit blend coverage
- **WHEN** the device-free check reads the shipped shader
- **THEN** each supported ID has exactly one matching branch, including Normal, and unrelated shader switches do not count

#### Scenario: Missing branch behind a default
- **WHEN** a scalar or RGB branch is removed while the fallback remains
- **THEN** the check fails for the missing ID

#### Scenario: Invalid branch inventory
- **WHEN** a branch ID is duplicated, unknown or assigned to the wrong dispatch
- **THEN** the check rejects the affected dispatch

### Requirement: Shared GPU parity inventory

The GPU parity suite SHALL derive its canonical modes from the same source as Rust blend IDs and shader branches and compare their output with the CPU reference.

#### Scenario: Canonical modes and exceptions
- **WHEN** the parity inventory is enumerated without a device
- **THEN** it covers each of the 26 current GPU IDs once, with Normal representing PassThrough and no entry for CPU-only Dissolve

#### Scenario: All modes retain pixel parity
- **WHEN** the GPU parity suite composites the blend scenes on a supported device
- **THEN** each canonical mode uses the GPU and differs from the CPU by at most one least significant bit per byte
