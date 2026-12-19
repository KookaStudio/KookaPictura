# Spec delta

## MODIFIED Requirements

### Requirement: Per-widget panel header action menu

Each panel group's tab header SHALL carry a context-action button at its far
right. Activating it SHALL show the menu of the panel that is current in the
group, so the menu follows the active widget. Each menu SHALL list that panel's
rows in a stable order and offer `Close` (close the active tab) and `Close Group`
(close the whole group) at the end. An entry that is not
implemented SHALL be shown disabled with the tooltip `<label> — not implemented
yet` and SHALL NOT fake behaviour. `Close` and `Close Group` SHALL close the
active panel and the group through the same close path the tab context menu
uses. The Layers panel's `Panel Options…` entry SHALL open the existing Panel
Options behaviour.

The fixed menu baseline SHALL use the following order. A line break within a
cell denotes a separator between groups. Submenu children appear in
parentheses. The shared close entries are appended after this inventory.
Panel-specific requirements govern specialized or dynamic rows and their
availability, including `ui/actions-panel`, `ui/adjustments-panel`,
`ui/type-panel-menus`, `ui/navigator-panel`, and `ui/history-panel`.

| Panel | Fixed rows before the close entries |
|---|---|
| Layers | New Layer…, Copy CSS, Copy SVG<br>Duplicate Layer…, Delete Layer, Delete Hidden Layers<br>Quick Export as PNG, Export As…<br>New Group…, New Group from Layers…, Collapse All Groups<br>New Artboard…, Artboard from Group…, Artboard from Layers…, Frame from Layers…, Convert to Frame<br>Lock Layers…<br>Convert to Smart Object, Edit Contents, Reset Transform, Convert to Layers<br>Blending Options…, Edit Adjustment…, Create Clipping Mask<br>Link Layers, Select Linked Layers<br>Merge Down, Merge Visible, Flatten Image<br>Animation Options<br>Panel Options… |
| Channels | New Channel…, Duplicate Channel…, Delete Channel<br>New Spot Channel…, Merge Spot Channel(s)<br>Split Channels, Merge Channels…, Channel Options…<br>Panel Options… |
| Paths | New Path…, Duplicate Path…, Delete Path, Save Path…<br>Make Work Path…, Make Selection…<br>Fill Path…, Fill Subpath…, Stroke Path…, Stroke Subpath…<br>Clipping Path…<br>Panel Options… |
| Color | Sliders (Grayscale, RGB, HSB, CMYK, Lab, Web Color Sliders)<br>RGB Spectrum, CMYK Spectrum, Grayscale Ramp, Current Colors, Make Ramp Web Safe |
| Swatches | New Swatch…<br>Display (Small Thumbnail, Large Thumbnail, Small List, Large List)<br>Preset Manager…, Load Swatches…, Save Swatches…, Save Swatches For Exchange…, Replace Swatches…, Reset Swatches<br>`(libraries list)` |
| Styles | New Style…<br>Display (Text Only, Small Thumbnail, Large Thumbnail, Small List, Large List)<br>Preset Manager…, Load Styles…, Save Styles…, Replace Styles…, Reset Styles<br>`(libraries list)` |
| Navigator | Panel Options… |
| Histogram | Uncached Refresh<br>Compact View, Expanded View, All Channels View<br>Show Channels In Color, Show Statistics |
| Info | Panel Options…<br>Color Samplers |
| History | Step Forward, Step Backward<br>New Snapshot…, Delete, Clear History<br>New Document<br>History Options… |
| Properties | Save Preset…, Load Preset…, Save Black & White Preset<br>Auto Options…, Curves Display Options…<br>Show Clipping For Black/White Points, Auto-Select Parameter, Auto-Select Targeted Adjustment Tool, Delete Current Preset, Reset Adjustment<br>Apply Mask, Delete Mask, Disable Mask |

`Make Ramp Web Safe`, the Histogram view and display rows, and `Color
Samplers` SHALL retain their checkable presentation. An unimplemented submenu
parent SHALL stay disabled when it contains no enabled actions.

#### Scenario: The header button shows the current panel's menu [m42_widgetmenu]

- **WHEN** the tab-header action button is activated for a group whose current
  panel is Layers
- **THEN** the Layers per-widget menu is shown

#### Scenario: Unimplemented entries are disabled with a tooltip [m42_widgetmenu]

- **WHEN** a per-widget menu contains an entry whose feature is not implemented
- **THEN** that entry is disabled and its tooltip is
  `<label> — not implemented yet`

#### Scenario: Close entries are present and act [m42_widgetmenu]

- **WHEN** a per-widget menu is shown and its `Close` or `Close Group` entry is
  chosen
- **THEN** the menu contains both entries, and choosing `Close` hides the active
  tab while `Close Group` hides the whole group

#### Scenario: Layers Panel Options still opens [m42_widgetmenu]

- **WHEN** `Panel Options…` is chosen from the Layers per-widget menu
- **THEN** the existing Layers Panel Options behaviour runs

#### Scenario: Fixed menu entries retain their grouping [panel_menu_inventory]

- **WHEN** a panel shows the fixed rows for its active widget
- **THEN** the rows follow the specified order and separators, submenu entries remain under their parent, and panel-specific commands obey their own availability rules
