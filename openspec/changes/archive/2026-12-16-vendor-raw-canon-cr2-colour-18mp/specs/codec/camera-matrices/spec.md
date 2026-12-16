## MODIFIED Requirements

### Requirement: Bodies without published sensitivities take a same-sensor sibling's matrices

`scripts/gen-camera-matrices.py` SHALL emit, for each source and basis, one
table row naming every proxy body of it under the proxy's own make and
model, with the fitted matrices of a seeded body whose sensor is the same or
closely related, each row commented with its basis. The proxies SHALL be the
Nikon D100 (as the D70), the Nikon D7100 (as the D5300, lower confidence),
the Nikon Coolpix P7100 (as the Canon PowerShot S90), and the Canon EOS
550D (Rebel T2i, Kiss X4), 60D, 1200D (Rebel T5, Kiss X70) and 7D (as the
EOS 600D, the same 18 MP APS-C sensor). On each of those bodies' samples the
600D's matrices miss the camera JPEG by less than the body's own
single-scene fit misses the other samples, but they are not within the
camera-JPEG fit's acceptance limit of 4 ΔE median: up to 5.3 median and
10.8 p90. Such matrices are approximate by construction.

#### Scenario: Proxy bodies take their sibling's matrices [camera_matrices_proxies]

- **WHEN** synthetic NEFs name make "NIKON CORPORATION" with "NIKON D100", "NIKON D7100" and "COOLPIX P7100", and synthetic CR2s name make "Canon" with "Canon EOS 550D", "Canon EOS REBEL T2i", "Canon EOS Kiss X4", "Canon EOS 60D", "Canon EOS 1200D", "Canon EOS REBEL T5", "Canon EOS Kiss X70", "Canon EOS 7D", "Canon EOS 7D Mark II", "Canon EOS 1100D", "Canon EOS REBEL T3" and "Canon EOS Kiss X50"
- **THEN** the Nikon proxies' colour matrices equal those of the D70, the D5300 and a synthetic CR2 naming "Canon PowerShot S90" respectively, each 18 MP Canon name has the matrices and illuminants of a synthetic CR2 naming "Canon EOS 600D", and the 7D Mark II and the three 1100D names have none

#### Scenario: An 18 MP body's CR2 decodes [cr2_18mp_camera_decodes]

- **WHEN** synthetic "Canon EOS 60D" and "Canon EOS 7D" CR2s with version-9 and version-7 colour data of multipliers (2189, 1024, 1024, 1574) at entry 63 are decoded with `decode_raw_source`
- **THEN** each decodes, and its as-shot white balance equals `as_shot_transform` of the image's colour tags and lies between 2000 K and 12000 K

#### Scenario: 18 MP renders follow the camera's JPEG [cr2_18mp_render_matches_camera]

- **WHEN** the 550D, 60D, Rebel T5 and 1200D samples are opened through File ▸ Open at their as-shot white balance and compared beside their embedded camera JPEGs
- **THEN** their hues follow the camera's rendering, apart from tone, saturation and lens corrections the open does not apply

### Requirement: Canon CR2 bodies take camera-JPEG matrices

CR2 bodies without published sensitivities that the owner supplies a sample
of SHALL take the matrices `scripts/fit-camera-jpeg-matrices.py` fits from
one sample CR2 each, by the method, acceptance limits, preset placement and
sample choice of "Canon CR3 bodies take camera-JPEG matrices": the PowerShot
G1 X Mark III. The camera rendering SHALL be IFD0's strip (the full-size
camera JPEG), make and model SHALL come from IFD0, and the presets from the
colour data (tag `0x4001`) of the Exif maker note, whose offsets count from
the file's start, read with the CR3 layouts and: for colour-data versions 7
and 9, Daylight at word 83; for version 10 of 1273 or 1275 words, Daylight
at word 103, each followed by Shade, Cloudy and Tungsten records five words
long; and for version -4, Daylight at word 103 followed by Shade, Cloudy and
Tungsten records eight words long. Each record ends in the temperature the
camera records. A sample the script's `REVIEW_REJECTED` names by SHA-256
SHALL be rejected with its recorded reason although it passes the limits.
The G1 X Mark III records its Tungsten preset at 3037 K, so it SHALL take its
D55 matrix alone. These matrices reproduce Canon's rendering and are
approximate.

#### Scenario: The G1 X Mark III takes its matrix [cr2_jpeg_matrices]

- **WHEN** a synthetic CR2 names make "Canon" and model "Canon PowerShot G1 X Mark III"
- **THEN** it has one colour matrix, under illuminant 20, and none under the second illuminant

#### Scenario: The G1 X Mark III matrix keeps white neutral [cr2_jpeg_matrices_white]

- **WHEN** its as-shot transform is built for an `AsShotNeutral` equal to its matrix's response to the CIE daylight white at 5503 K
- **THEN** the neutral is positive and the reported temperature is 5503 K within 2 %

#### Scenario: A G1 X Mark III CR2 decodes [cr2_jpeg_camera_decodes]

- **WHEN** a synthetic "Canon PowerShot G1 X Mark III" CR2 with version -4 colour data of multipliers (1361, 1024, 1024, 1333) at entry 71, written as UNDEFINED bytes, is decoded with `decode_raw_source`
- **THEN** it decodes, and its as-shot white balance equals `as_shot_transform` of the image's colour tags and lies between 2000 K and 12000 K

#### Scenario: The CR2 fit is reproducible [cr2_jpeg_fits_generated]

- **WHEN** `scripts/fit-camera-jpeg-matrices.py` is run on the CR2 samples `camera-jpeg-fits.json` names, then `scripts/gen-camera-matrices.py`
- **THEN** both outputs are rewritten byte for byte

#### Scenario: G1 X Mark III renders follow the camera's JPEG [cr2_render_matches_camera]

- **WHEN** the G1 X Mark III sample is opened through File ▸ Open at its as-shot white balance and compared beside its embedded camera JPEG
- **THEN** its colours follow the camera's rendering, apart from tone, lens corrections and clipped highlights the open does not reproduce
