## Decisions

Apply the established shape eligibility checks in the Rust transaction.
Preserve existing behavior when there is no active shape layer.

Encode an empty result as a vector mask with the PSD initial-fill record set
to unfilled and no subpaths. Keep the existing permissive interpretation
for unmarked empty masks. Refuse an empty result if inherited inversion,
bypass, or reduced density would reveal fill outside the outline. Preserve
the explicit state when re-encoding a mask
during document geometry changes.

## Risks

The PSD format specifies the initial-fill record. Pictura save and reopen
coverage checks the written representation and its rendered result.
