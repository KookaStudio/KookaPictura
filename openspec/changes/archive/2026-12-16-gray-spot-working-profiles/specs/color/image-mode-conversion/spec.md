## MODIFIED Requirements

### Requirement: Grayscale, RGB, CMYK, and Lab conversions

`convert_mode(doc, target, profiles)` SHALL convert to Grayscale, RGB, CMYK, or
Lab, keep the document's bit depth, and return an error without mutating `doc`
when the conversion is unavailable. `profiles` MAY be absent for a library
caller; the application SHALL always supply the working RGB, working CMYK, and
working Gray profiles from Color Settings.

- Grayscale SHALL convert each composite and layer RGB triple from the
  document's RGB profile (sRGB when untagged) to the working Gray profile with
  lcms2 and the supplied conversion options when a working Gray profile is
  supplied, at 8 bits and at a retained 16-bit store's own depth, and SHALL tag
  the result with the working Gray. Without a working Gray profile, Grayscale
  SHALL replace each triple with its Rec. 601 luma
  `(299 R + 587 G + 114 B + 500) / 1000`. Either way it SHALL leave a single
  color channel, and a retained 32-bit store SHALL be reduced by luma at its
  own depth.
- RGB SHALL convert a gray plane from the document's Gray profile (the working
  Gray when untagged) to sRGB when a working Gray profile is supplied, and leave
  the document in the untagged sRGB working space. Without one, RGB SHALL
  replicate a gray plane into three. Leaving a recorded source mode SHALL drop
  that mode and its stores.
- CMYK SHALL encode each RGB plane set through the working CMYK profile when one
  is supplied, using the working RGB profile as the source and the supplied
  rendering intent and black-point-compensation setting. When no working CMYK
  profile is supplied, CMYK SHALL fall back to the documented profile-free black
  generation (`K = max(R, G, B)`, each ink `round(255 · C / K)` in the stored
  convention). After a profile-aware conversion the document SHALL carry the
  working CMYK profile in image resource `1039`.
- Lab SHALL encode with the profile-free CIELAB transform.

For CMYK and Lab, the encoded planes SHALL be retained as the document's and
each layer's source store, and the working RGB SHALL become what those planes
decode to. Leaving a Bitmap document SHALL first rebuild a Background layer
from its composite. The working-Gray conversion is an approximation of
Photoshop's and SHALL be documented as one.

#### Scenario: Grayscale is a rounded luma

- **WHEN** a library caller converts an RGB layer pixel `(10, 200, 30)` to Grayscale without a working Gray profile
- **THEN** the layer has one color channel and the pixel is `124`

#### Scenario: Grayscale uses the working Gray profile [mode_gray_working]

- **WHEN** an RGB document is converted to Grayscale with Gray Gamma 2.2 as the working Gray
- **THEN** each gray value equals the lcms2 sRGB → Gray Gamma 2.2 conversion within one level, at 8 and 16 bits, and the document is tagged Gray Gamma 2.2

#### Scenario: The application converts through the working Gray [mode_gray_app]

- **WHEN** Image > Mode > Grayscale is chosen in the application with Gray Gamma 1.8 as the working Gray
- **THEN** the result differs from the luma value, matches the lcms2 conversion within one level, and one undo restores the RGB pixels

#### Scenario: RGB converts through the Gray profile [mode_gray_to_rgb]

- **WHEN** a Grayscale document tagged Gray Gamma 1.8 is converted to RGB with a working Gray supplied
- **THEN** each RGB value equals the lcms2 Gray Gamma 1.8 → sRGB conversion within one level and the document carries no profile

#### Scenario: A CMYK conversion uses the working profile

- **WHEN** an RGB document is converted to CMYK with Photocraft Coated CMYK as the working CMYK profile
- **THEN** the retained CMYK planes are the lcms2 conversion from the working RGB profile, image resource `1039` carries the working CMYK profile, and a re-read with the profile yields the converted working RGB within tolerance

#### Scenario: A CMYK conversion without a working profile uses the fallback

- **WHEN** a library caller converts an RGB document to CMYK without supplying a working CMYK profile
- **THEN** the retained planes use the documented profile-free black generation and the result remains readable by the profile-free read path

#### Scenario: A CMYK conversion saves as CMYK

- **WHEN** a converted CMYK document is written and read back
- **THEN** the file is header mode CMYK, its planes equal the retained store,
  and the read working RGB equals the converted working RGB within the
  profile round-trip tolerance
