## MODIFIED Requirements

### Requirement: The selection becomes the filter mask

When a Smart Filter is applied with an active selection and the object has no filter mask, the apply operation SHALL use the selection's coverage and enable the mask. Editing an existing filter SHALL retain the existing mask state. An object that already has a mask SHALL keep it. Applying the first Smart Filter to an object with no mask or selection SHALL create an enabled mask that reveals the filter everywhere. Appending to an existing maskless stack without a selection SHALL leave it maskless.

#### Scenario: A selection becomes the mask [sfa_mask_from_selection]

- **WHEN** Gaussian Blur, Lens Correction, or Pictura Raw is first applied with the left half selected
- **THEN** the enabled mask uses the selection coverage and the composite filters only the left half

#### Scenario: An existing mask is kept [sfa_mask_kept]

- **WHEN** another Smart Filter is applied with a selection to an object that carries a mask
- **THEN** the original mask is unchanged

#### Scenario: The first filter creates a white mask [sfa_white_filter_mask]

- **WHEN** the first Smart Filter is applied with no selection
- **THEN** its enabled white mask reveals the filter everywhere and survives native save and reopen

#### Scenario: No selection makes no mask [sfa_no_selection]

- **WHEN** the filter mask is deleted and another filter is applied without a selection
- **THEN** the stack grows and the mask stays absent

## ADDED Requirements

### Requirement: Applying a Smart Filter deselects

When a Smart Filter commit succeeds, the live pixel selection SHALL be cleared as Deselect does: the selection marquee is removed and the previous selection is kept so Reselect can restore it. A refused apply or a cancelled preview SHALL leave the selection unchanged.

#### Scenario: Commit deselects after using the selection [sfa_deselect_after_apply]

- **WHEN** Gaussian Blur is applied with the left half selected
- **THEN** the filter mask uses the selection coverage and the live selection is cleared, with Reselect able to restore it
