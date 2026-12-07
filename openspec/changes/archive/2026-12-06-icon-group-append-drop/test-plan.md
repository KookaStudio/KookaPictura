# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `pc_icon_group_append` | Restore the legacy default layout, switch the primary column to iconic, and drag `channelsPanel` below the last icon of the first group (`stylesPanel`). | `channelsPanel` is the first group's final panel, the group count is unchanged, the indicator is visible at the append index (`titleCount`) and drawn at or below the last icon, and no new group is created. | `tst_panels_parity::iconGroupDropAppendsBelowNonLastGroup` |
| `pc_icon_group_append_last` | Drag `channelsPanel` below the last icon of the bottom group (`characterStylesPanel`). | `channelsPanel` is the bottom group's final panel and the group count is unchanged. | `tst_panels_parity::iconGroupDropAppendsBelowLastGroup` |
| `pc_icon_group_append_same` | Drag `colorPanel` below its own group's last icon (`stylesPanel`). | The group order becomes `swatchesPanel`, `stylesPanel`, `colorPanel`, and the group count is unchanged. | `tst_panels_parity::iconGroupDropAppendsWithinGroup` |
| `pc_icon_group_append_gap` | Drop `channelsPanel` on the first divider, `colorPanel` below the bottom group, then `swatchesPanel` above the top group. | Each drop creates a new one-panel group at that boundary, and the group count rises by one per drop. | `tst_panels_parity::iconGroupDropBoundariesStillCreateGroups` |
| `pc_icon_group_append_center` | Drag `channelsPanel` onto the centre of `swatchesPanel` in the first group. | `channelsPanel` is inserted at `swatchesPanel`'s former index, and the group count is unchanged. | `tst_panels_parity::iconGroupDropIconCentreInsertsAtIndex` |
