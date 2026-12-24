# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| [healing_tip_picker] | Open the canvas popup, inspect geometry and size inputs, and edit fields. | Fields update the tip and unsupported input has a warning. | tst_healing_options::rightClickBrushPopup |
| [healing_tip_dabs] | Configure a rotated narrow tip, sparse spacing and a pressure scale in the engine. | Mask bounds and painted samples reflect these values. | pictura-paint::healing_tip_configuration_changes_coverage |
| [healing_thumbnail_pattern] | Click the thumbnail chooser, resize it and select a tile. | Named thumbnail-only cells and the resize grip are available and a tile selects the corresponding pattern. | tst_healing_options::patternSource |
| [healing_clone_presentation] | Open Clone Source in an expanded column and in rail mode. | The original panel is shown once and the rail uses its flyout. | tst_healing_options::cloneSourcePresentation |
| [healing_diffusion] | Compare repairs at diffusion 1 and 7 and check the legacy control. | High diffusion smooths the covered pixels and alpha is preserved. | pictura-paint::healing_diffusion_smooths_the_repair, tst_healing_options::controls |
| [healing_sample_pointer] | Send Alt mouse clicks through the canvas in both source modes. | Only Sampled updates the slot. Neither paints or alters the foreground. | tst_healing_options::cloneSourcePrecedence |
