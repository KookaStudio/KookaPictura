## ADDED Requirements

### Requirement: Open As and Open list SVG

`File > Open As…` SHALL list `SVG (*.SVG)` and open the chosen file with the SVG importer whatever its suffix. A file that is not SVG SHALL report the format mismatch. `File > Open` SHALL list `SVG (*.SVG)`, and All Formats SHALL include `*.SVG`.

#### Scenario: Open As forces the SVG importer [open_as_svg]

- **WHEN** an SVG named `drawing.dat` and a PNG are each opened with Open As and the SVG format
- **THEN** the first opens as layers and the second reports `format mismatch or damaged file.`
