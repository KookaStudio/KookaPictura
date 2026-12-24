## ADDED Requirements

### Requirement: Embedded Smart Object thumbnail pixels

The Layers panel SHALL sample the unfiltered embedded source for a Smart Object without raster channels, preserving placement in Entire Document mode.

#### Scenario: Source pixels follow the saved revision [smart_contents_pixels]

- **WHEN** a solid layer becomes an embedded Smart Object and its PSB is edited and saved
- **THEN** both thumbnail modes show the original source before save and the new source after save

### Requirement: Double-click edits Smart Object contents

Double-clicking the content thumbnail of an eligible Smart Object SHALL dispatch Edit Contents for that row. Embedded PSD/PSB SHALL open a named private PSB editor tab under `compositing/smart-object-layer-actions`. Supported direct links SHALL use the linked source editor. Layer names, masks, and effects SHALL retain their own double-click actions.

#### Scenario: Open embedded contents from the thumbnail [smart_contents_thumbnail]

- **WHEN** a user double-clicks an embedded Smart Object's content thumbnail
- **THEN** a temporary editor tab SHALL open and saving its edits SHALL update the origin

## MODIFIED Requirements

### Requirement: Full Smart Objects menu, row block, and panel flyout

`Layer ▸ Smart Objects` SHALL offer, in order and separated into the listed
groups: Convert to Smart Object, New Smart Object via Copy; Reveal in File
Manager, Update Modified Content, Update All Modified Content, Inspect Linked
Source…, Edit Contents, Reset Transform, Relink to File…, Relink to Library
Graphic…, Replace Contents…, Export Contents…; Embed Linked, Embed All Linked,
Convert to Linked…, Convert to Layers; Stack Mode; Rasterize. Reveal in File
Manager SHALL open the containing folder of a supported linked source's
recorded local path and SHALL be disabled for embedded, non-local, or absent
links. Update Modified Content and Update All Modified Content SHALL run the
consent-gated link inspection for the current linked source or each distinct
supported linked source and SHALL be disabled with no eligible linked source.
Relink to File… SHALL be enabled for a supported external record; Relink to
Library Graphic…, Embed Linked, and Embed All Linked SHALL remain disabled
unimplemented placeholders; Convert to Linked…, Replace Contents…, Export
Contents…, Edit Contents, Reset Transform, Convert to Layers, Stack Mode, and
Rasterize SHALL follow their existing eligibility and SHALL dispatch their real
commands. The Layers panel flyout and smart-object row block SHALL match the
order and states above.

#### Scenario: The Layer Smart Objects submenu lists every action in order [lpr_smart_layer_menu]

- **WHEN** the Layer menu's Smart Objects submenu is opened
- **THEN** it contains every listed row in the stated order with its separators,
  and each row's enabled state follows the selected smart object
- **AND** on an embedded fixture Edit Contents, Reset Transform, Replace
  Contents…, Export Contents…, Convert to Linked…, and Convert to Layers are
  enabled while Reveal in File Manager, Update Modified Content, Relink to File…,
  and Relink to Library Graphic… are disabled
- **AND** on an external fixture Reveal in File Manager, Update Modified
  Content, Update All Modified Content, Inspect Linked Source…, and Relink to
  File… are enabled. Edit Contents is enabled for an eligible local linked source, and Convert to Linked… is disabled;
  Reveal in File Manager opens the recorded source's containing folder

#### Scenario: The Layers panel flyout lists the full ordered menu [lpr_smart_panel_menu]

- **WHEN** the Layers panel flyout is opened with a smart object selected
- **THEN** the static rows appear in the stated order with Close and Close Tab
  Group appended, and the smart-object rows enabled on a plain layer or
  smart-object layer follow their registry command eligibility and label state
