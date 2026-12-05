# imaging/filter-gallery delta

## MODIFIED Requirements

### Requirement: Filter Gallery thumbnails toggle

The Filter Gallery SHALL provide a checkable toggle that shows and hides the
thumbnail pane, drawn with the bundled `panel.rightClose` icon while the pane is
shown and `panel.rightOpen` once it is hidden, on the same button surface as the
other icon buttons.

#### Scenario: The toggle reflects the pane [fg_thumbnails_toggle]

- **WHEN** the toggle is clicked
- **THEN** the thumbnail pane hides and the toggle shows the open icon, and a
  second click restores the pane and the close icon
