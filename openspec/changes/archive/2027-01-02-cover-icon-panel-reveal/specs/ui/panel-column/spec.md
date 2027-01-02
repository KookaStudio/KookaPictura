## ADDED Requirements

### Requirement: Explicit reveal of a hidden icon rail panel

With panel chrome visible, Window and Help Search SHALL show the requested panel in its rail flyout while keeping the column collapsed to icons.

#### Scenario: Window restores History in the default rail [history_window_reveal]
- **WHEN** the user hides History and selects it again in Window
- **THEN** the History action is checked and the panel content is visible in the rail flyout

#### Scenario: Help Search opens and outlines History [history_search_reveal]
- **WHEN** the user hides History and presses Enter on the History panel result in Help Search
- **THEN** the History action is checked and the reveal outline surrounds the visible panel in the rail flyout
