## ADDED Requirements

### Requirement: Layer-menu adjustment creation runs the New Layer dialog

Choosing an adjustment kind from `Layer > New Adjustment Layer` SHALL open the
New Layer dialog before any layer is created. The dialog's name SHALL default to
the kind's layer name followed by one more than the highest number already
used after that name in the document (`Levels 1`, then `Levels 2`), selected
so typing replaces it. Accepting the dialog SHALL create one adjustment layer of
that kind, recorded as one history state, carrying the dialog's name, color
label, blend mode, opacity, and Use Previous Layer to Create Clipping Mask
choice. An empty name SHALL keep the kind's layer name. Cancelling the dialog
SHALL create no layer and record no history state. The dialog SHALL NOT offer
Fill With Mode-Neutral Color, which has no meaning for an adjustment layer. When
the document closes or stops being active while the dialog is open, accepting it
SHALL create no layer. The Layer > New Adjustment Layer commands SHALL be
reported modal, so the control server refuses to dispatch them.

#### Scenario: Accepting the dialog applies its options [adj_layer_menu_dialog]

- **WHEN** Layer > New Adjustment Layer > Levels… is chosen and the New Layer dialog is accepted with name `Tone`, color Red, mode Multiply, opacity 128, and clipping checked
- **THEN** the dialog offers the selected name `Levels 1` and no mode-neutral fill option, and one Levels adjustment layer named `Tone` is added and selected, with the Red label, Multiply mode, opacity 128 and clipping set, and one history state is recorded

#### Scenario: Cancelling the dialog creates nothing [adj_layer_menu_cancel]

- **WHEN** Layer > New Adjustment Layer > Curves… is chosen and the New Layer dialog is cancelled
- **THEN** the layer count and history count are unchanged

#### Scenario: A document closed under the dialog gets no layer [adj_dialog_document_closed]

- **WHEN** two documents are open, Layer > New Adjustment Layer > Levels… is chosen in the active one, that document is closed while the dialog is open, and the dialog is then accepted
- **THEN** no layer is added to the remaining document

#### Scenario: The control server refuses the adjustment-layer commands [adj_layer_commands_modal]

- **WHEN** the command catalogue's modal list is read
- **THEN** it contains every Layer > New Adjustment Layer entry

#### Scenario: The engine applies the dialog options [adj_new_layer_options]

- **WHEN** an adjustment layer is built with a name, color, blend key, opacity, and clipping, and again with an empty name and an unknown blend key
- **THEN** the first layer carries every option, and the second keeps the kind's layer name and Normal mode
