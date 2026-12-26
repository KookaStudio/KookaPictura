# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| m41_groups | Compare fresh and applied Essentials. Activate a main tab and show Navigator. Load a legacy layout without the rail, then open Navigator before History | The Essentials arrangements agree. Navigator opens from its rail home. The missing rail returns beside the existing main column with History before Navigator | `tst_workspaces::freshLayoutMatchesEssentialsApply`, `tst_panel_host::workspacePlacement` |
| The Essentials main column holds three groups | Inspect the factory tabs | All three groups have their assigned members | `tst_workspaces::freshSessionUsesEssentialsDefault` |
| The Essentials secondary column is iconic | Inspect rail groups and hidden state | All rail tabs have their assigned homes | `tst_workspaces::freshSessionUsesEssentialsDefault` |
| Existing placement | Activate another group and show Channels before and after hiding it | Original group and slot preserved | `tst_panel_host::menuPlacement` |
| Group close | Hide a sibling then close and reopen the group, including an auto-show rail icon | Only the formerly visible members return | `tst_panel_host::restorePlacement` |
| Removed rail | Close adjacent columns, reload and reopen in either order. Also load a legacy layout with a hidden rail | Column and flyout return in place | `tst_panel_host::restorePlacement` |
| Floating group | Close a float, reload and reopen. Also apply an empty legacy session, show one tab and tear it off again | Saved sessions restore geometry and tabs. A fresh session starts docked and creates only one float on tear-off | `tst_panel_host::restorePlacement` |
| Unassigned fallback | Activate dock, rail, float or dropped tab then show Notes | Unassigned panel joins selected group | `tst_panel_host::menuPlacement` |
| Empty primary | Hide History then reload and toggle chrome | Empty rail stays hidden | `tst_panel_host::workspacePlacement` |
| Workspace isolation | Customize Essentials, switch to Painting, return and reset | Each placement follows its workspace and reset clears it | `tst_panel_host::workspacePlacement` |
| Docked target | Activate a docked group and show Notes | Notes joins and becomes current in the docked group | `tst_panel_host::menuPlacement` |
| Rail target | Activate a rail flyout and show Notes | Notes becomes current in the rail flyout | `tst_panel_host::menuPlacement` |
| Floating target | Activate a floating group and show Notes | Notes joins and becomes current in the float | `tst_panel_host::menuPlacement` |
| Workspace round trip | Place Notes in an active group, save and reload the workspace | Notes retains its newly assigned group and column | `tst_panel_host::menuPlacement` |
