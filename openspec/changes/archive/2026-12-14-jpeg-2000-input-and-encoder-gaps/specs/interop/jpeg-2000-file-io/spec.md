## ADDED Requirements

### Requirement: JPEG 2000 accepted-input ceilings

The application SHALL refuse JPEG 2000 input whose grid geometry, component
geometry, sample signedness or colour space is outside the accepted set, and it
SHALL NOT construct a document from it. A nonzero whole-image origin and a
nonzero per-component origin SHALL be refused rather than sampled with a
saturating shift. A component with XRsiz or YRsiz greater than one (subsampled
4:2:2 or 4:2:0 geometry) SHALL be refused rather than point-sampled. A signed
colour or alpha component SHALL be refused. Enumerated colour other than sRGB
(16) or grayscale (17) and ICC colour other than a matching Gray or RGB profile
SHALL be refused, including SYCC (18), CMYK (12) and CIELab (14). Actual Part 2
JPX and Part 6 JPM containers SHALL be refused, while JP2-branded content under
a JPX or JPM suffix SHALL still be treated as JP2. Each refusal SHALL be pinned
by a regression test so the ceiling cannot be removed silently.

#### Scenario: Refuse nonzero origin and subsampled geometry [jp2-geometry-ceiling]
- **WHEN** a JP2 or J2K declares a nonzero whole-image or per-component origin, or a component with XRsiz or YRsiz greater than one
- **THEN** import is refused and no pixel-shifted or chroma-replicated document is constructed

#### Scenario: Refuse signed samples [jp2-signed-ceiling]
- **WHEN** a JP2 or J2K declares a signed colour or alpha component
- **THEN** import is refused instead of interpreting the samples as unsigned

#### Scenario: Refuse non-Gray/RGB colour [jp2-colour-ceiling]
- **WHEN** a JP2 declares enumerated SYCC, CMYK or CIELab colour, or ICC colour that is not a matching Gray or RGB profile
- **THEN** import is refused instead of mapping the samples to RGB

### Requirement: JPEG 2000 transform selection

The JPEG 2000 writer SHALL let the reversible 5/3 and irreversible 9/7 wavelet
transforms be selected independently of the lossless or lossy rate. An explicit
Reversible choice SHALL use the 5/3 transform at any rate, an explicit
Irreversible choice SHALL use the 9/7 transform at any rate, and an Automatic
choice SHALL use the reversible transform when the output is lossless and the
irreversible transform when it is lossy. The options dialog SHALL offer the
irreversible transform while Lossless is selected instead of forcing the choice
back to Automatic, and the encoded codestream SHALL record the selected
transform.

#### Scenario: Transform is independent of lossless [jp2-transform]
- **WHEN** a document is saved with Lossless selected and the Irreversible transform, and again with Lossless cleared and the Reversible transform
- **THEN** each codestream records the chosen transform, the irreversible one is not bit-exact, and the reversible lossless one round-trips exactly
