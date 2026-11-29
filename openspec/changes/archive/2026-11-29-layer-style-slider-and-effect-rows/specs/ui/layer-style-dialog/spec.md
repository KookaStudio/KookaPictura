## ADDED Requirements

### Requirement: Numeric slider track seeking

The Layer Style dialog's linear and exponential numeric sliders SHALL seek immediately on a left press on the track outside the handle, then follow the pointer until the matching release. Track input SHALL use the current Qt style's handle travel, orientation and inversion, and SHALL quantize and clamp to the existing slider range. Direct handle drags, keyboard and wheel input SHALL retain native behavior. The slider SHALL use its existing number-field and preview bindings. Blend If handles are outside this requirement.

#### Scenario: Track press and held move seek the live value [style-slider-seek]

- **WHEN** the user presses on an opacity track away from the handle, moves while held, and then releases
- **THEN** the handle, number field and live preview follow the quantized position from press onward, movement after release does not edit the value, and Cancel restores the opening style and history

#### Scenario: Distance seeks on its existing scale [style-slider-distance]

- **WHEN** the user presses and drags on the shadow Distance track and then edits the numeric field
- **THEN** the slider clamps at its travel limits, the numeric field follows the existing exponential mapping, and the field can still move the slider

#### Scenario: Native handle offset and track direction [style-slider-native]

- **WHEN** the user starts on an off-center point of an opted-in slider handle or seeks on a vertical or reversed slider track
- **THEN** a handle press leaves its value unchanged and the drag preserves its grab offset, while track seeks follow the active style's direction
