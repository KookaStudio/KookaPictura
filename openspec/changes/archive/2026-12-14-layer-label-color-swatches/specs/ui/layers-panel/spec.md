## ADDED Requirements

### Requirement: New Layer Color drop-down shows label swatches

The Color drop-down of the New Layer dialog SHALL list None, Red, Orange,
Yellow, Green, Blue, Violet and Gray, in that order, with a separator between
None and Red. Each colour item SHALL show a box filled with the label colour
the Layers panel paints on rows, and None SHALL show a crossed empty box. The
same drop-down SHALL appear in every dialog built on the New Layer dialog: New
Layer, New Group, New Fill Layer, New Adjustment Layer, and the name-and-colour
variant used for Layer from Background. Choosing an item SHALL store the same
label value as before, 0 for None and 1–7 for Red through Gray.

#### Scenario: Colour items carry swatches in label colours [label_swatches]

- **WHEN** the New Layer dialog is opened
- **THEN** the Color drop-down lists None, a separator, then Red, Orange, Yellow, Green, Blue, Violet and Gray, and each colour item's icon is filled with that label's Layers-panel colour while None's icon is not

#### Scenario: The chosen label value is unchanged [label_swatch_value]

- **WHEN** Violet is chosen in the Color drop-down and the dialog is accepted
- **THEN** the dialog's result carries label value 6

#### Scenario: The name-and-colour variant matches [label_swatches_name_only]

- **WHEN** the name-and-colour variant of the dialog is opened
- **THEN** its Color drop-down has the same items, separator and icons as the New Layer dialog's
