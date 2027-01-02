## MODIFIED Requirements

### Requirement: Pictura Raw bottom bar

The dialog SHALL align the zoom/Fit controls, the comparison controls,
and the Done/Cancel/OK actions on one baseline, and SHALL show a resize grip in
the bottom-right corner below the OK action.

#### Scenario: The bottom controls share a baseline [rb_baseline]

- **WHEN** the dialog is shown
- **THEN** the comparison controls and the OK button have the same bottom
  edge

#### Scenario: A resize grip sits below OK [rb_size_grip]

- **WHEN** the dialog is shown
- **THEN** a visible size grip lies below the OK button at the bottom-right
  corner

