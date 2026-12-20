## ADDED Requirements

### Requirement: New Brush preset applies saved options

A preset authored with New Brush SHALL preserve the brush tip's orientation
and roundness and apply each transform once. Capture Brush Size in Preset
SHALL control whether selecting a preset restores its saved diameter or
keeps the active diameter. Use Sample Size SHALL restore the sample's longer
dimension in either case. Include Tool Settings SHALL control whether
selecting the preset restores opacity, flow, and blend mode. These choices
SHALL survive saving and loading a native Brushes library. Existing preset
rows without these options SHALL retain their previous selection behavior.

#### Scenario: An angled elliptical brush retains its footprint [bpo_geometry]

- **WHEN** a brush with a quarter-turn angle and 50% roundness is saved and reselected
- **THEN** its stamp retains the original orientation and approximate width and height

#### Scenario: Brush size capture controls preset selection [bpo_size]

- **WHEN** a native library containing presets saved with and without size capture is loaded, and each is selected at a different active size
- **THEN** only the captured preset changes the active diameter, while Use Sample Size restores the original sample dimension for the other preset

#### Scenario: Tool settings opt in survives a native round trip [bpo_settings]

- **WHEN** a native library containing presets saved with and without Include Tool Settings is loaded, and each is selected after changing opacity, flow, and blend mode
- **THEN** only the opted-in preset restores those saved values

#### Scenario: An older sampled preset follows its original diameter [bpo_legacy]

- **WHEN** an existing sampled preset without a size capture choice is selected
- **THEN** the preset's existing diameter behavior is preserved
