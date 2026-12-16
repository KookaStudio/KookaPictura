## MODIFIED Requirements

### Requirement: Variations command and availability

The system SHALL provide `Image > Adjustments > Variations…` as a
dialog-opening command for the active pixel layer or embedded Smart Object. It
SHALL be enabled only on 8-bpc documents in RGB, CMYK, Lab, or Grayscale modes
and SHALL be disabled at 16 and 32 bpc and in Bitmap and Indexed modes. On an
embedded Smart Object it SHALL apply as a Smart Filter
(`imaging/smart-filter-variations`); on a raster layer it SHALL remain
destructive. Variations SHALL remain dialog-only: it SHALL have no
adjustment-layer entry, no Adjustments-panel tile, no PSD adjustment-layer
encoding, and SHALL stay outside the adjustment catalogue.

#### Scenario: Menu entry follows the 8-bit rule [variations_menu_depth]

- **WHEN** `tst_variations::menuAndDepthAvailability` and
  `pictura-script::variations_requires_eight_bit` inspect the command at 8, 16,
  and 32 bpc
- **THEN** the menu entry is labelled `Variations…`, enabled at 8 bpc, and
  disabled at 16 and 32 bpc

#### Scenario: Eight-bit document modes are enabled [variations_modes]

- **WHEN** `tst_variations::enabledInEightBitModes` switches an 8-bpc document
  through RGB, CMYK, Lab, and Grayscale, then Bitmap and Indexed
- **THEN** Variations is enabled in the first four modes and disabled in Bitmap
  and Indexed

#### Scenario: No layer or Smart Object entry [variations_not_smart]

- **WHEN** `tst_variations::smartObjectEnabledAndNoLayerEntry` selects an
  embedded Smart Object and opens the Layer and Adjustments menus
- **THEN** Variations is enabled on the 8-bpc Smart Object and appears in no
  adjustment-layer or Adjustments-panel entry
