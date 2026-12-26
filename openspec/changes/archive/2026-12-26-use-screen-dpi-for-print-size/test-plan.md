| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `vm_zoom_200` | Invoke 200% from 50% | Zoom is 2.0 | `tst_view_menu::zoomPresets` |
| `vm_print_size` | Dispatch at 72 and 300 ppi at standard and 2× scale | Zoom uses physical DPI in widget units, falls back to logical DPI, or stays unchanged if neither is valid, within zoom limits | `tst_view_menu::zoomPresets` |
| `vm_zoom_no_document` | Close all documents | Both presets disabled | `tst_view_menu::zoomPresets` |
| `vm_print_invalid` | Supply distinct physical and logical DPI, invalid readings and invalid PPI | Prefer physical, fall back to logical, preserve zoom without a usable ratio | `tst_view_menu::printSizeMeasurements` |
| `ztm_menu` | Right-click the Zoom slot | Presets appear without a flyout triangle | `tst_command_tree::toolboxZoomMenu` |
| `ztm_apply` | Choose each preset including Print Size at 72 ppi | Presets zoom the active canvas and Print Size follows the View command density and fallback at 72 ppi | `tst_command_tree::toolboxZoomMenu` |
