| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| Active layer changes | Select distinct layers and a nested group. | Title shows the active document and selected name. | `tst_active_layer_title::selectionChanges` |
| Active layer is renamed | Rename the active layer. | Title shows the new name. | `tst_active_layer_title::rename` |
| Active document changes | Switch between documents with differently named active layers. | Title follows the active document and layer. | `tst_active_layer_title::documentSwitch` |
| No active layer | Clear layer selection and close the document. | Title has no layer component. | `tst_active_layer_title::noActiveLayer` |
| Proof setup remains visible | Enable proof colors with an active layer. | Title retains proof, document, and layer details. | `tst_active_layer_title::proof` |
| Multiple layers selected | Select multiple layers with an anchor. | Titles show the anchor name. | `tst_active_layer_title::multipleSelection` |
| Floating and tiled document windows | Float and tile windows from active and inactive documents, then change their active layer. | Each title tracks its own document and layer; tabs retain existing labels. | `tst_active_layer_title::documentWindows` |
| Undo and redo restore layer state | Rename or change the active layer and undo and redo the change. | Titles reflect restored names and targets. | `tst_active_layer_title::undoRedo` |
