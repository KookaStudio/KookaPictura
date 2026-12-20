## ADDED Requirements

### Requirement: Save as Photoshop PDF action parameter labels

The Actions tree SHALL render the compiled-in `Save as Photoshop PDF` action's
single `Save` step with its recorded parameters in the Photoshop-style labels
shown in the action panel: `As: Photoshop PDF`, `Preset: “High Quality Print”`,
`Description: “Use these settings to create PDF documents for quality
printing.”`, `Downsample Size: 300 per inch`, `Downsample Threshold: 450 per
inch`, `Compression Type: 7`, `Registry Name: “”`, and `With Lower Case`. The
Save step SHALL show the required modal state.

#### Scenario: Save as Photoshop PDF tree labels render [ap_tree_save_as_photoshop_pdf_params]

- **WHEN** the Save as Photoshop PDF action is expanded in the Actions tree
- **THEN** its Save step shows the documented parameter rows in order and the
  required modal state
