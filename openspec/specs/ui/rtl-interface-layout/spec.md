# ui/rtl-interface-layout Specification

## Purpose
Support right-to-left interface languages without changing document-space interaction.

## Requirements

### Requirement: Interface direction follows the active language

The shell SHALL use the text direction of the successfully installed UI catalog at startup, independent of the system numeric locale. Source English, German, and Finnish SHALL use left-to-right layout; bundled and imported Arabic and Hebrew SHALL use right-to-left layout. An unavailable or invalid imported selection SHALL use the direction of the actual fallback language. Self-test SHALL retain left-to-right English behavior. Changes to a saved language SHALL apply after restart.

#### Scenario: Imported RTL catalog applies after restart [rtl_import]
- **WHEN** a valid imported Arabic or Hebrew catalog is selected and the application restarts
- **THEN** the translated interface uses right-to-left direction and missing messages fall back to English

#### Scenario: Bundled Arabic and Hebrew catalogs apply at startup [rtl_bundled]
- **WHEN** the bundled Arabic or Hebrew catalog is selected explicitly or through the system UI language and the application starts
- **THEN** the translated interface uses right-to-left direction with the selected bundled catalog

#### Scenario: LTR and fallback reset direction [rtl_fallback]
- **WHEN** an English, German, or Finnish interface is selected, or an unavailable or invalid import falls back to an LTR language
- **THEN** the shell uses left-to-right direction regardless of the system UI direction

#### Scenario: Self-test is deterministic [rtl_selftest]
- **WHEN** the self-test starts under an RTL system locale
- **THEN** it uses English and left-to-right layout

### Requirement: Shell mirrors without changing canvas coordinates

An RTL interface SHALL mirror menus, toolbox and docked panel layout. The document and Blur Gallery canvases and their rulers and scrollbars SHALL retain their LTR coordinate orientation and physical interaction direction, independent of shell direction. Restarting with a different interface direction SHALL preserve document coordinates and pointer-to-document mapping.

#### Scenario: Chrome mirrors [rtl_chrome]
- **WHEN** the same standard workspace is opened with LTR and RTL interface languages
- **THEN** menus, toolbox and dock areas reflect the RTL layout while retaining their commands and panel identities

#### Scenario: Canvas remains stable [rtl_canvas]
- **WHEN** the same document is shown in LTR and RTL interfaces with equal viewport geometry, zoom, and offset
- **THEN** the same pointer positions map to the same document coordinates, ruler origin and ticks retain their direction, and horizontal scrollbar movement pans in the same direction in both document and Blur Gallery canvases

### Requirement: Mixed-direction data and numeric locale remain correct

The interface SHALL keep file paths and numeric measurements intelligible in translated RTL labels without changing underlying values. Numeric formatting SHALL continue to follow the system numeric locale independently of UI language.

#### Scenario: Filename and measurement in RTL [rtl_bidi]
- **WHEN** an RTL translated label includes a Latin filename and a signed decimal measurement
- **THEN** each inserted value retains its natural internal order and the actual filename and numeric value are unchanged

#### Scenario: Numeric locale differs from UI language [rtl_numeric]
- **WHEN** an RTL catalog is active under a comma-decimal numeric locale
- **THEN** a numeric field accepts and displays the system decimal separator and preserves the same stored value

### Requirement: Panel tab drops follow the mirrored order

The shell SHALL resolve panel tab drops and show insertion indicators in the active interface direction.

#### Scenario: Drop a panel at a mirrored tab boundary [rtl_panel_tab_drop]

- **WHEN** a panel is dragged over a boundary between visible tabs in a right-to-left group
- **THEN** the indicator SHALL mark that boundary and dropping SHALL place the panel there
