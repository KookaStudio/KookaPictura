# imaging/adaptive-wide-angle-auto Specification

## Purpose
Adaptive Wide Angle's Auto correction: matching an installed lens profile to
the image's EXIF and undoing its radial distortion under a rectilinear lens.

## ADDED Requirements

### Requirement: Auto correction from a lens profile

`AwaParams` SHALL carry six radial distortion coefficients `c1 … c6` on the
layer's half-diagonal, zero by default, in `LensModel`'s convention: an
undistorted point at radius `r` shows the source radius
`r · (1 + c1 r + … + c6 r⁶)`. A Perspective lens SHALL undo them before its
projection, so a straight scene line the polynomial bent traces a great
circle, and its inverse SHALL re-apply them. The `adaptive-wide-angle` kind
SHALL have 14 slots: the existing seven, then Auto's profile id and the six
coefficients; Correction slot 3 SHALL build a Perspective lens with those
coefficients, and every other Correction SHALL ignore them. The workspace
SHALL match the installed lens profiles to the image's EXIF Make, Model and
Lens Model as Lens Correction's Auto-Align pass does; when one matches,
Correction SHALL list Auto first and open on it, and Auto SHALL hide Focal
Length, Crop Factor and As Shot, which the EXIF still fills. With no match
Auto SHALL not be offered. OK in Auto SHALL commit Correction 3 with the
profile id and coefficients, and Last Filter Settings SHALL reopen on Auto
from those slots without the profile being installed.

#### Scenario: Distortion round-trips and straightens [awa_auto_distortion]

- **WHEN** `pictura-filters::auto_distortion_round_trips_and_straightens`
  bends points of a straight scene line by a barrel polynomial and maps them
  through a Perspective lens carrying the same coefficients
- **THEN** each point maps back to itself within 1e-6 px, and their
  directions lie on one great circle within 1e-6

#### Scenario: Slot 3 builds Perspective with the coefficients [awa_auto_slots]

- **WHEN** `pictura-filters::auto_slots_build_perspective_with_distortion`
  builds the kind from slots naming Correction 3 and six coefficients, then
  from slots naming Fisheye with the same coefficients
- **THEN** the first is Perspective with those coefficients and the second
  carries none

#### Scenario: A matching profile opens on Auto [awa_auto_opens]

- **WHEN** `tst_adaptive_wide_angle::autoOpensOnAMatchingProfile` opens the
  workspace on a document whose EXIF matches the bundled ACME profile, then
  picks Perspective
- **THEN** Correction lists Auto, Fisheye, Perspective, Full Spherical with
  Auto selected and Focal Length, Crop Factor and As Shot hidden; after
  Perspective they are shown

#### Scenario: No profile, no Auto [awa_auto_absent]

- **WHEN** `tst_adaptive_wide_angle::opensWithControls` opens the workspace
  on an image with no EXIF
- **THEN** Correction lists only Fisheye, Perspective and Full Spherical

#### Scenario: Auto commits its profile and reopens [awa_auto_commit]

- **WHEN** `tst_adaptive_wide_angle::autoCommitsItsProfile` presses OK in
  Auto, then reopens a workspace with the committed slots
- **THEN** the slots hold Correction 3, a non-zero profile id and the
  profile's radial coefficient, and the reopened workspace is on Auto
