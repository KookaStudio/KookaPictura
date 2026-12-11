## MODIFIED Requirements

### Requirement: Scripted pattern layouts

The Fill dialog SHALL offer Scripted Patterns with Brick Fill, Cross Weave, Random Fill, Spiral and Symmetry Fill when a pattern is available. Each layout SHALL reproduce the committed Photoshop capture set for that script within a visual-similarity tolerance, verified against black-box exports made with a fixed asymmetric tile at an even square and an odd non-square canvas (the committed set is Photoshop CC 2015; Photoshop CS6 was not available and the five scripts are assumed unchanged from CS6); the implementation MUST NOT be derived from Adobe source code, binaries or shipped scripts. Placement, rotation, mirroring or symmetry, gap structure and any colour variance SHALL follow the captured behavior. Brick SHALL stagger alternating rows, Cross Weave SHALL alternate perpendicular orientations, Random SHALL scatter placements, Spiral SHALL progress outward along a spiral, and Symmetry SHALL mirror placements about a center. Output SHALL be deterministic from a fixed seed: repeated fills with the same tile, script and target SHALL reproduce exactly, and a script the captures show to be non-deterministic SHALL be matched by its statistical envelope rather than exact positions. Work SHALL be bounded and an operation exceeding the admitted work or allocation bounds SHALL be refused without a partial edit. A scripted fill SHALL honor selection, blend mode, opacity, preserve transparency, and one-step undo. Cancelling SHALL make no change.

#### Scenario: Match the Photoshop capture set [pattern_scripts_exact]

- **WHEN** each of the five scripts fills the fixed asymmetric tile over the even square and odd non-square capture canvases
- **THEN** each layout matches its committed Photoshop capture within the script's stated visual-similarity tolerance for placement, orientation, symmetry and gap structure, and no Adobe source was consulted

#### Scenario: Fixed-seed reproducibility [pattern_scripts_seed]

- **WHEN** the same tile, script and target are filled twice, including Random Fill
- **THEN** both results are identical, and a captured non-deterministic script matches its capture's statistical envelope

#### Scenario: Captured colour variance [pattern_scripts_variance]

- **WHEN** the Photoshop captures show per-stamp colour variance for a script
- **THEN** the layout reproduces that variance deterministically with a comparable distribution, and a script without captured variance introduces none

#### Scenario: Distinct reproducible layouts [pattern_scripts]

- **WHEN** a suitable asymmetric tile and sufficiently large destination are filled twice with each of the five scripts
- **THEN** each script reproduces its own result and exhibits its specified geometry

#### Scenario: Small and excessive scripted fills [pattern_script_bounds]

- **WHEN** a script fills a small region or its requested work exceeds the admitted bounds
- **THEN** the small region completes deterministically, and an excessive operation is refused without a partial edit or history state

#### Scenario: Scripted fill respects normal editing [pattern_script_edit]

- **WHEN** a script is applied with a selection, opacity and preserve transparency and then undone
- **THEN** only eligible pixels change under those settings, and undo restores the prior image

#### Scenario: Cancel scripted fill [pattern_script_cancel]

- **WHEN** a scripted fill dialog is cancelled
- **THEN** pixels and history remain unchanged
