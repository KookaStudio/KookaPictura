## ADDED Requirements

### Requirement: OpcodeList3 is applied after the demosaic

`demosaic` SHALL apply the image's `OpcodeList3` to the camera RGB it
interpolates, starting from the bounds the reader recorded, before it
returns. A SuperCCD grid is turned upright first; a SuperCCD RAF carries no
opcodes. A warp's output copy SHALL count against the budget with the rest
of the output, and an image without `OpcodeList3` SHALL demosaic exactly as
before.

#### Scenario: A warp is charged to the budget [demosaic_opcode_budget]

- **WHEN** a 64 × 64 CFA DNG with an `OpcodeList3` `WarpRectilinear` is demosaiced with a `max_document_bytes` that fits the output once but not twice
- **THEN** `demosaic` fails with `PsdError::Invalid`, and the same DNG without the list demosaics
