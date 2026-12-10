## ADDED Requirements

### Requirement: Alt-click and the panel menu create through the New Layer dialog

A plain click on an Adjustments panel adjustment icon SHALL create the
adjustment layer without a dialog. An Alt/Option-click on an adjustment icon,
and any choice of an adjustment row in the panel menu, with or without a
modifier, SHALL open the New Layer dialog, then create the layer with the
dialog's options on OK and nothing on Cancel. The panel
menu rows SHALL keep the enablement of the matching Layer > New Adjustment Layer
command. While a transform is pending, an adjustment icon SHALL create nothing
and open no dialog, plain or Alt-clicked.

#### Scenario: Alt-clicking an icon opens the dialog [adj_icon_alt_dialog]

- **WHEN** the Levels icon is Alt-clicked and the New Layer dialog is accepted with name `Alt Levels`
- **THEN** one Levels adjustment layer named `Alt Levels` is added and selected

#### Scenario: A pending transform blocks the icons [adj_icon_transform_pending]

- **WHEN** a transform is pending and the Levels icon is Alt-clicked
- **THEN** no dialog opens and the layer count is unchanged

#### Scenario: A panel-menu choice opens the dialog [adj_panel_menu_dialog]

- **WHEN** the panel menu's Levels row is chosen without a modifier and the New Layer dialog is accepted, then chosen again with Alt held and accepted
- **THEN** the dialog offered `Levels 1`, then `Levels 2`, and two Levels adjustment layers with those names are added, one history state each

#### Scenario: Cancelling the panel menu's dialog creates nothing [adj_panel_menu_cancel]

- **WHEN** the panel menu's Curves row is chosen and the New Layer dialog is cancelled
- **THEN** a dialog was shown and the layer and history counts are unchanged
