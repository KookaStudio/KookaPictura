## MODIFIED Requirements

### Requirement: Repeatable effect groups

On supported styles the dialog SHALL let users add and independently edit additional Stroke, Inner Shadow, Color Overlay, Gradient Overlay, and Drop Shadow effects. Move commands SHALL stop at the selected type's boundaries, and deletion SHALL remove only the selected instance, including when it is the original singleton. Compositing SHALL follow the order within each type. The footer effects menu SHALL expose effect visibility without discarding effect settings. All instances SHALL participate in scaling, global light, bounds, cache invalidation, rasterization and Create Layers as applicable.

A style with a repeated type SHALL be saved as Photoshop CC's `lmfx` block, each repeatable type present as its `*Multi` list, and a style without one as `lfx2`; the two SHALL never both be written. An imported `lmfx` block SHALL be read, rendered and editable like an authored style, taking precedence over an `lfx2` beside it, and an `lfx2` carrying Pictura's earlier instance lists SHALL still read. Repeat authoring SHALL be visibly unavailable on a legacy-only `lrFX` style or an effects block that does not parse, and opening and cancelling SHALL leave those blocks byte-for-byte intact. Pictura SHALL preserve its authored instances through PSD and PSB save and reopen and SHALL save a compatibility composite that includes them.

#### Scenario: Same-type edit and ordering [style-repeat-edit]
- **WHEN** an extra Color Overlay is added, edited, reordered across the original, hidden using the footer menu, shown and deleted, and the original is moved or deleted
- **THEN** preview, row state and compositing reflect each operation independently and other effect kinds remain unaffected

#### Scenario: Existing styles and save round trip [style-repeat-save]
- **WHEN** each of the five singleton effect families gains an independently edited repeat and the document is saved and reopened as PSD and PSB
- **THEN** the ordered instances remain editable in Pictura and the saved compatibility composite includes their appearance

#### Scenario: Legacy and opaque lists are preserved [style-repeat-opaque]
- **WHEN** a legacy-only `lrFX` style or an effects block that does not parse is opened in the dialog and cancelled
- **THEN** repeat authoring is visibly unavailable and the original block remains byte-for-byte unchanged

#### Scenario: Repeats participate in rendering paths [style-repeat-paths]
- **WHEN** repeated effects are scaled, use global light, affect bounds, are edited after caching, or are materialized by rasterizing or Create Layers
- **THEN** every applicable instance participates and the resulting appearance agrees with the composited style

#### Scenario: A repeated type writes lmfx [style-repeat-lmfx-write]
- **WHEN** a second Inner Shadow is added to a style that also has a Drop Shadow, and later deleted
- **THEN** the layer carries only an `lmfx` block whose `innerShadowMulti` holds two entries and `dropShadowMulti` one, and after the deletion only the original `lfx2` bytes

#### Scenario: Imported lmfx is read, rendered and edited [style-repeat-lmfx-read]
- **WHEN** a layer carries Photoshop CC's `lmfx` with two strokes beside a stale `lfx2`, and a stroke instance is edited
- **THEN** both strokes are listed, read and rendered, repeat authoring is available, and the edit leaves a single `lmfx` block

#### Scenario: Earlier Pictura instance lists still read [style-repeat-pictura-lists]
- **WHEN** an `lfx2` carries a Pictura instance list and one of its instances is edited
- **THEN** every instance reads and renders, and the edited style is saved as `lmfx` without the Pictura list

#### Scenario: Other applications see every instance [style-repeat-interchange]
- **WHEN** a style with two Inner Shadows is saved as PSD and opened with psd-tools
- **THEN** psd-tools lists both Inner Shadows with their own opacities

#### Scenario: Style commands carry lmfx [style-repeat-commands]
- **WHEN** an `lmfx` style is copied and pasted onto another layer, cleared, or its shape stroke is replaced or removed
- **THEN** the pasted layer has every instance, clearing leaves no effects block, and the shape stroke edits only the first Stroke instance, promoting the next on removal
