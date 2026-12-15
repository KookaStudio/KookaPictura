## ADDED Requirements

### Requirement: Fill acts inside the blend for eight modes

For Color Burn, Linear Burn, Color Dodge, Linear Dodge, Vivid Light, Linear
Light, Hard Mix and Difference, a layer's Fill SHALL enter the blend function
instead of scaling the source alpha. Fill SHALL pull the source toward the
mode's neutral colour: white for the burns, black for the dodges and Difference,
50 % grey for Vivid Light and Linear Light. Hard Mix SHALL use
`clamp((Cb − F·(1 − Cs)) / (1 − F))` below Fill 100 %. Fill 0 % SHALL leave the
backdrop unchanged, and Fill 100 % SHALL equal the plain formula. Over a
transparent backdrop the layer's coverage SHALL still scale by Fill. Every other
mode SHALL keep treating Fill as coverage. The CPU and GPU compositors SHALL
agree within ±1 LSB. The formulas are approximations of Adobe's unpublished
ones.

#### Scenario: Hard Mix at Fill 50 % is a smooth ramp [fill_hard_mix_smooth]

- **WHEN** a solid colour layer in Hard Mix at Opacity 100 % and Fill 50 % lies over a 256-step grey ramp
- **THEN** each output channel equals `clamp(2·Cb + Cs − 1)` within one level, and the red channel takes more than 100 distinct values

#### Scenario: The eight modes follow the fill-inside formula [fill_inside_formula]

- **WHEN** a solid layer in each of the eight modes at Fill 50 % is composited over a grey ramp
- **THEN** every pixel equals the fill-inside blend of backdrop and source within one level

#### Scenario: Fill and Opacity differ for the eight modes [fill_vs_opacity]

- **WHEN** the same layer is composited once at Fill 50 % and Opacity 100 % and once at Fill 100 % and Opacity 50 %
- **THEN** the two composites differ for each of the eight modes, and are identical for Multiply, Screen and Overlay

#### Scenario: Fill 0 % hides the layer [fill_inside_zero]

- **WHEN** a layer in one of the eight modes has Fill 0 %
- **THEN** the composite equals the backdrop alone

#### Scenario: Coverage over transparency scales by Fill [fill_inside_transparent]

- **WHEN** a layer in one of the eight modes at Fill 50 % lies over a transparent backdrop
- **THEN** the output alpha is about 50 % and the colour is the layer's colour

#### Scenario: Fill 100 % and other modes are unchanged [fill_inside_identity]

- **WHEN** the fill-inside blend is evaluated at Fill 100 % for any mode, or at any Fill for a mode outside the eight
- **THEN** it equals the plain blend formula

#### Scenario: The GPU matches the CPU [fill_inside_gpu]

- **WHEN** each of the eight modes at Fill 50 % is composited on the GPU, over an opaque base and over transparency
- **THEN** every byte matches the CPU composite within ±1

#### Scenario: Photoshop side-by-side [fill_inside_photoshop]

- **WHEN** the issue's portrait with a red Color Fill in Hard Mix at Fill 50 % is rendered in Pictura and in Photoshop CS6
- **THEN** the two look alike: smooth tones, no posterised bands
