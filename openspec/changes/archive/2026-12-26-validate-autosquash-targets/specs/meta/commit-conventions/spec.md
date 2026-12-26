## ADDED Requirements

### Requirement: Autosquash commits validate their targets

Local and PR commit validation SHALL accept Git's `fixup! `, `squash! ` and
`amend! ` prefixes while enforcing the conventional type and issue suffix
on the target subject.

#### Scenario: Autosquash target validation [autosquash_headers]

- **WHEN** a contributor prefixes a conventional numbered header or an invalid target with an autosquash directive
- **THEN** the numbered target passes and targets with an unknown type or missing issue fail
