## MODIFIED Requirements

### Requirement: Commands a Smart Object cannot take are disabled

On an embedded Smart Object, the Filter menu SHALL disable Liquify, Vanishing
Point, Lens Blur, and Displace, and a direct request for one SHALL be refused
with a message to rasterize the object. Adaptive Wide Angle SHALL stay enabled:
its step carries its constraints (`imaging/adaptive-wide-angle-smart-filter`). Image >
Adjustments SHALL be disabled, except Shadows/Highlights
(`imaging/smart-filter-shadow-highlight`) and Variations
(`imaging/smart-filter-variations`), which apply as Smart Filters. A layer-mask
target SHALL keep both enabled.

#### Scenario: Excluded filters are disabled [sfa_excluded_disabled]

- **WHEN** `pictura-filters::smart_capable_excludes_cs6_list`,
  `pictura-filters::resource_kinds_are_not_smart_capable`, and
  `tst_smart_filter_apply::excludedFiltersDisabledOnSmartObject` check the
  catalogue and the Filter menu over a Smart Object
- **THEN** the four kinds are not smart-capable, every resource-reading kind
  except Adaptive Wide Angle is excluded, and their menu entries are disabled
  while Gaussian Blur and Adaptive Wide Angle are enabled

#### Scenario: Adjustments are disabled [sfa_adjustments_disabled]

- **WHEN** `tst_smart_filter_apply::adjustmentsDisabledOnSmartObject` and
  `tst_smart_filter_apply::variationEnabledOnSmartObject` select a Smart Object
- **THEN** Image > Adjustments entries other than Shadows/Highlights and
  Variations are disabled, and enabled again on a raster layer
