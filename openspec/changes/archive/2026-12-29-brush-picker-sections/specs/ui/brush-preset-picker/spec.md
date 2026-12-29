# ui/brush-preset-picker Delta

## ADDED Requirements

### Requirement: Brush sections and search

The Brush Preset picker SHALL list brushes under section headers. Built-in
brushes SHALL be grouped as General, Dry Media, Wet Media, and Special Effects
Brushes. Brushes imported from a `.abr` file SHALL be grouped under its file name,
and that name SHALL survive saving the library. Other brushes SHALL be under My
Brushes. Clicking a header SHALL collapse or expand its section.

The Search Brushes field SHALL be visible by default whenever the grid is. It
SHALL keep the brushes whose own name or section name contains the text, ignoring
case, including those in collapsed sections. Show Search Bar SHALL hide it.

#### Scenario: Built-in brushes are listed in families [bpp_sections]

- **WHEN** the picker opens with the default library
- **THEN** every brush is under one of the four families and each header takes a full row

#### Scenario: An imported file is a section [bpp_section_import]

- **WHEN** a `.abr` file is imported and the library is saved and read back
- **THEN** its brushes are listed under the file name both times

#### Scenario: A header collapses its section [bpp_section_collapse]

- **WHEN** a header is clicked, a brush in it is searched for, and the header is clicked again
- **THEN** the brushes hide, the search still finds the brush, and all of them return without changing the current brush

#### Scenario: Search is ready when the picker opens [bpp_search_default]

- **WHEN** the picker opens and part of a brush or section name is typed
- **THEN** the search field is already visible and only matching brushes and their headers remain
