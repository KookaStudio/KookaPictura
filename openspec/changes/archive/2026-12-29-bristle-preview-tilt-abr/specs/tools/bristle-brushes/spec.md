## MODIFIED Requirements

### Requirement: Bristle tip model

A brush tip SHALL be either the existing smooth profile or a bristle tip. A
bristle tip SHALL carry a Shape, Bristles (0–100 %), Length (0–500 %),
Thickness (0–200 %), and Stiffness (0–100 %). A bristle tip with Bristles 0 SHALL
still paint at least one bristle. The default tip SHALL remain the smooth
profile, and a smooth tip SHALL paint exactly the pixels it painted before this
change.

#### Scenario: A smooth tip is unchanged

- **WHEN** a stroke with no bristle tip is painted after this change
- **THEN** its pixels are identical to the same stroke before the change

#### Scenario: Zero bristles still paint

- **WHEN** a bristle tip with Bristles 0 paints a dab
- **THEN** the dab covers at least one pixel

### Requirement: Bristle shapes and tracks

The ten Shapes SHALL be Point, Blunt, Curve, Angle, and Fan, each in a Round and
a Flat family. A Round shape SHALL gather its bristle roots toward the sides as
a round head does and a Flat shape SHALL space them evenly along a line, so
their union has a round versus a chiselled outer edge. Point variants SHALL set
the outer bristles back, Blunt variants SHALL keep them level, and Angle
variants SHALL slant the root line. The shape numbers stored before this list
SHALL keep their shape and pixels. Fan variants SHALL spread each track outward from the root, and
Curve variants SHALL bend the root line. Tracks SHALL be tapered capsules, and
Bristles, Length, and Thickness SHALL set the count, length, and width of those
tracks.

#### Scenario: Flat and round marks differ

- **WHEN** a Flat tip and a Round tip paint one dab with the same size and
  bristle count
- **THEN** the Flat dab's cross-section has a wider, flatter extent than the
  Round dab's

#### Scenario: Bristles changes the streak count

- **WHEN** the Bristles value rises from low to high
- **THEN** the number of bristle tracks in a dab rises

#### Scenario: Length and thickness change the mark

- **WHEN** Length rises or Thickness rises
- **THEN** the mark reaches farther along the stroke or its streaks become
  wider

#### Scenario: Every shape is distinct [brs_ten_shapes]

- **WHEN** each of the ten Shapes builds a dab with the same size and seed
- **THEN** no two shapes give the same tracks, and Photoshop's codes 0-9 each map to one shape

## ADDED Requirements

### Requirement: Tilt-driven bristle projection

With Shape Dynamics and Brush Projection on, a bristle dab SHALL turn its tracks
toward the direction of the pen's tilt on the canvas and lengthen them, by an
amount that grows with the tilt and with Tilt Scale. Both tilt axes SHALL count,
and Brush Pose overrides SHALL replace the device tilt. Brush and Mixer Brush
strokes SHALL project alike. Without tilt, at Tilt Scale 0, or with Brush
Projection off, the dab SHALL be the unprojected one. The dab's bounds SHALL
contain every projected track.

#### Scenario: Tilt lengthens and turns the fan [brs_tilt_projects]

- **WHEN** a bristle dab is painted with the pen tilted right, down, and up, with Brush Projection on
- **THEN** the mark reaches farther in the direction of each tilt than the upright pen's mark

#### Scenario: Projection off ignores tilt [brs_tilt_needs_projection]

- **WHEN** a bristle dab is painted with a tilted pen and Brush Projection off, or with an upright pen and Brush Projection on
- **THEN** its pixels match the unprojected dab

#### Scenario: Tilt Scale 0 ignores tilt [brs_tilt_scale]

- **WHEN** Brush Projection is on, Tilt Scale is 0, and the pen is tilted
- **THEN** the pixels match the upright pen's dab

#### Scenario: Projected tracks stay in bounds [brs_tilt_bounds]

- **WHEN** any Shape at the longest Length is leaned in several directions
- **THEN** every track ends inside the dab's reported reach

#### Scenario: The Mixer Brush projects too [brs_tilt_mixer]

- **WHEN** a Mixer Brush dab with a bristle tip is painted with the pen tilted down and Brush Projection on
- **THEN** the mark reaches farther down than the upright pen's mark

### Requirement: Bristle head geometry

The engine SHALL give the bristle head as strands turned by a yaw and a pitch,
ordered back to front and scaled to stay inside a unit square at every rotation.
The strands SHALL follow the Shape, Bristles, Length, Thickness, Stiffness,
angle, pressure, and projected tilt, and the same inputs SHALL give the same
strands.

#### Scenario: The head turns [brs_head_turns]

- **WHEN** a flat head is viewed at yaw 0 and at yaw 90
- **THEN** it is much narrower at 90, and yaw 360 matches yaw 0

#### Scenario: The head fits [brs_head_fits]

- **WHEN** every Shape is turned through a full range of yaw and pitch at short and long Lengths
- **THEN** no strand leaves the unit square

#### Scenario: The head follows the settings [brs_head_settings]

- **WHEN** Bristles, Thickness, angle, pressure, or the projected tilt changes
- **THEN** the strands change
