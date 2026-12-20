## MODIFIED Requirements

### Requirement: The develop turns camera RGB into cropped, oriented 16-bit working RGB

`develop_raw` SHALL take camera RGB, white-balance it at the chosen
temperature and tint and convert it to linear ProPhoto (`white_balance_transform`
and `to_pro_photo`), scaling by `2^BaselineExposure` in linear light before the
clip so a negative value can recover highlights the positive stop would clip.
When the colour tags carry a valid `ProfileToneCurve` (DNG tag 50940, monotone
0..1 input/output float pairs), the develop SHALL apply that curve to linear
ProPhoto before the crop; a malformed curve SHALL be ignored. It SHALL then
apply the default crop rounded to whole pixels and clamped to the image, apply
the TIFF orientation (1–8), and convert linear ProPhoto to 16-bit sRGB through
lcms2. The output SHALL be interleaved RGB at 16 bits per channel.

#### Scenario: A neutral grey develops to sRGB grey [raw_develop_neutral_grey]

- **WHEN** a camera whose `ColorMatrix1` is XYZ-D50-to-linear-ProPhoto at D50 with neutral (1, 1, 1) develops a uniform camera value of 0.18 at the as-shot white balance
- **THEN** every output pixel has three equal channels within 64 counts at sRGB 0.18 encoded (0.4613 of full scale) within 0.01

#### Scenario: A warmer temperature makes the image redder [raw_develop_white_balance]

- **WHEN** the same grey develops at 3000 K and at 9000 K, tint 0
- **THEN** the red-to-blue ratio at 9000 K is greater than at 3000 K

#### Scenario: Baseline exposure scales linear light [raw_develop_baseline_exposure]

- **WHEN** a uniform 0.1 grey develops with `BaselineExposure` 0 and with 1
- **THEN** the second result encodes linear 0.2 within 0.01, and a 0.8 grey with `BaselineExposure` 1 clips to white

#### Scenario: Negative exposure recovers clipped camera highlights [raw_develop_baseline_before_clip]

- **WHEN** a camera with a positive baseline exposure and values above the normal white level develops with a negative Exposure offset that leaves a non-zero baseline
- **THEN** the negative offset recovers highlight separation before the clip instead of scaling a clipped white

#### Scenario: A profile tone curve maps linear ProPhoto [raw_develop_profile_tone_curve]

- **WHEN** a DNG camera colour carries a `ProfileToneCurve` mapping linear input 0.5 to output 0.25 and a uniform 0.5 camera grey develops
- **THEN** the output encodes sRGB 0.25 within 0.01 of full scale

#### Scenario: A DNG profile tone curve tag is read [raw_develop_profile_tone_curve_tag]

- **WHEN** a synthetic DNG IFD0 carries tag 50940 as float input/output pairs
- **THEN** the decoded colour tags contain the same pairs

#### Scenario: The default crop is applied [raw_develop_default_crop]

- **WHEN** a 12 × 10 camera image with a crop at (2, 1) of 8 × 6 develops
- **THEN** the output is 8 × 6 and its top-left pixel is the camera pixel at (2, 1)

#### Scenario: Orientation rotates and mirrors [raw_develop_orientation]

- **WHEN** a 4 × 2 image with one marked corner develops with each orientation 1–8
- **THEN** orientations 5–8 produce 2 × 4 and 1–4 produce 4 × 2, and the marked pixel lands where the TIFF orientation table puts it
