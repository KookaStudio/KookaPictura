## ADDED Requirements

### Requirement: Properties icon semantics

The Properties panel SHALL use theme-rendered icons matching the active context and each command. Existing Sol symbols or adaptations SHALL be reused where applicable.

#### Scenario: Document and transform icons [documentIcons]
- **WHEN** Document or Pixel Layer properties appear
- **THEN** the header, orientation, view, guide and reflection controls identify their respective actions

#### Scenario: Mask state and action icons [maskIcons]
- **WHEN** raster and vector masks are added or selected
- **THEN** creation icons change to target icons and apply and rasterize use distinct action artwork

#### Scenario: Adjustment commands [adjustmentIcons]
- **WHEN** Curves is selected
- **THEN** the adjustment header, point editing and previous preview use distinct icons

#### Scenario: Theme rendering [renderIcons]
- **WHEN** the installed Properties artwork renders at panel sizes
- **THEN** the glyphs have visible, tintable and distinct marks
