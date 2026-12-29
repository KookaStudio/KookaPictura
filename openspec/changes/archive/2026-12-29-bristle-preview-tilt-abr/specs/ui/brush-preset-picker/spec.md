## ADDED Requirements

### Requirement: Imported bristle presets apply

Choosing an imported bristle preset SHALL turn the bristle toggle on, set its
Shape, Bristles, Length, Thickness, and Stiffness, set the size, angle, and
spacing, and leave no sampled tip selected. The preset SHALL have a thumbnail.

#### Scenario: An imported bristle brush is chosen [bpp_imported_bristle]

- **WHEN** an `.abr` file with one bristle brush is imported and that brush is chosen
- **THEN** the controller reports a bristle tip with the file's shape, settings, size, and spacing
