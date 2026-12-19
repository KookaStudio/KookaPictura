## Design

### Action definition

`Save as Photoshop PDF` is compiled into `ActionLibrary::default_set()` after
`Quadrant Colors` (tenth action, before Duplicate Layer). It has one enabled
`Save` step:

- `file.saveAs` with `dialog_options = DialogOptions::REQUIRED`, so playback
  uses modal replay and the step shows the required modal state.
- Params: `as: "Photoshop PDF"`, `preset: "High Quality Print"`,
  `description: "Use these settings to create PDF documents for quality
  printing."`, `downsamplePpi: 300`, `downsampleAbovePpi: 450`,
  `compression: 7`, `registryName: ""`, `lowerCase: true`. No `in` path, so
  playback asks where to save instead of writing to a fixed location.
- The action uses the green palette color.

### Save dialog playback

`file.saveAs` becomes a context handler for modal replay: when its recorded
`as` value names Photoshop PDF (or PDF/PDP) it calls
`ImportSaveCoordinator::saveAsPhotoshopPdfWithDialog`, which opens the Save As
dialog with the Photoshop PDF filter preselected. After the path is confirmed
(adding `.pdf` when omitted), the Save Adobe PDF dialog is seeded from the
step's settings: the preset's canonical options first, then `description`,
`downsamplePpi`, `downsampleAbovePpi`, `compression`, and `registryName`.
Invalid values such as Photoshop's compression code 7 leave the preset's
compression in place. Cancelling the Save As dialog returns false so modal
replay reports cancellation and stops playback.

The `file.saveAs` executor keeps the recorded-path behavior and also handles a
missing `in` path with PDF params by running the same interactive PDF flow.

### High Quality Print preset

The built-in `[High Quality Print]` description becomes "Use these settings to
create PDF documents for quality printing." and its registry name becomes
empty, so the action's preset, description, and registry name agree and the
Save Adobe PDF dialog shows the preset unmodified.

### Tree labels

`actions_tree_params` orders `file.save`/`file.saveAs` parameters as As,
Preset, Description, Downsample Size, Downsample Threshold, Compression Type,
Registry Name, In (only when non-empty), and With Lower Case (only when true),
and renders the Photoshop-style labels shown in the action panel.

### Palette upgrade and tests

The default-actions revision advances to 12. Revision 12 inserts a missing
`Save as Photoshop PDF` in default order (after Quadrant Colors and before
Duplicate Layer) once; a deliberately deleted action is not re-added after
revision 12 is recorded. Rust tests cover the default set, upgrade path, and
step params. The Qt suite `tst_actions_save_pdf` covers the tree labels, the
palette upgrade, the save dialog/PDF dialog flow, and cancellation.
