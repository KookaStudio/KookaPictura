## MODIFIED Requirements

### Requirement: Three frozen, sourced baselines

The tracker SHALL assess three baselines: Photoshop CS6 Standard, Photoshop CS6
Extended, and the Photoshop CC desktop release named by the assessment. It SHALL
record each baseline's exact version or edition and preserve assessment dates in the baseline history.
CS6 Standard SHALL exclude the Extended-only feature groups; CS6 Extended SHALL
include them; video and the Timeline SHALL remain in CS6 Standard. The CC
baseline SHALL be derived from the CS6 inventory by removing features Adobe
retired and adding capabilities Adobe introduced and still ships in the named
release. Every `N/A` applicability SHALL have a reason, and every retirement or
CC-only addition SHALL cite an Adobe source. The CC inventory SHALL be researched
from Adobe's public release notes and help, not inferred from the CS6 list. The
baseline section SHALL cite the Adobe source that names the CC release.

#### Scenario: The baselines name their versions and date [pt_baselines]

- **WHEN** a reader opens the tracker's baseline section
- **THEN** each of CS6 Standard, CS6 Extended, and CC names its version or
  edition, the CC baseline cites the Adobe source that names the release, and
  the baseline history records assessment dates and assessed Pictura commits

#### Scenario: CS6 Standard excludes only Extended-only groups [pt_cs6_editions]

- **WHEN** the tracker assesses an Extended-only feature such as 3D,
  measurement, or DICOM against CS6 Standard
- **THEN** that baseline's applicability is N/A and the edition rule is the
  stated reason

#### Scenario: A retirement is N/A in CC with a source [pt_cc_retired]

- **WHEN** Adobe retired a CS6 feature before the named CC release
- **THEN** the CC applicability is N/A and the row cites the retirement source

#### Scenario: A CC-only capability is N/A in CS6 [pt_cc_added]

- **WHEN** a capability exists in the named CC release but not in CS6
- **THEN** both CS6 applicability cells are N/A and the row cites the Adobe
  source that establishes the CC capability

#### Scenario: The CC inventory is researched [pt_cc_researched]

- **WHEN** a reader checks a CC-only or retired row
- **THEN** the Notes cell cites an Adobe release-note or help source for the
  named CC release, not an inference from the CS6 inventory

### Requirement: The tracker preserves baseline history

The tracker SHALL preserve all recorded assessments and add snapshots only for
a release or explicit assessment. Each snapshot SHALL record the assessment
date, the assessed Pictura commit, the CS6 Standard and Extended counts, and
the CC version and counts. The same assessed commit and CC version SHALL appear
at most once. A new Photoshop major SHALL add a snapshot while preserving the
previous baseline's entries.

#### Scenario: A new assessment appends history [pt_baseline_history]

- **WHEN** a release or explicit assessment is recorded
- **THEN** the checker can generate the new row from the assessed checkout's inventory and the previous snapshots remain valid even as current coverage changes

#### Scenario: Invalid snapshots fail validation [pt_snapshot_validation]

- **WHEN** a snapshot repeats an assessed commit and CC version, has malformed metadata, or gives a percentage inconsistent with its own counts
- **THEN** the checker exits non-zero and names the problem

### Requirement: Maintenance and arithmetic check

A pull request that ships or removes a feature SHALL update its capability rows
in the same pull request that updates `ROADMAP.md`. Row IDs SHALL stay stable.
A new Photoshop major SHALL trigger a new frozen baseline and assessment. The
standard-library-only `scripts/check-parity.py` SHALL validate the Markdown
inventory, unique IDs, applicability and scope, N/A reasons, evidence paths,
source and member tokens, tracking links, and automated test references. Its
self-check SHALL run with the checker in the docs-only fast path, the parallel
batch of `scripts/verify-fast.sh`, and the guards CI workflow. The checker SHALL
reject a committed live headline, category summary, rolling coverage paragraph,
or live assessment metadata in the inventory.

#### Scenario: The update rule is stated [pt_update_rule]

- **WHEN** a feature ships or is removed
- **THEN** the tracker and contributor rules direct the author to edit the affected capability rows and roadmap together

#### Scenario: Arithmetic drift fails the check [pt_drift]

- **WHEN** a contributor adds back a hand-maintained report table, rolling coverage paragraph, or live assessment header
- **THEN** the checker exits non-zero and identifies the field

#### Scenario: Duplicate IDs fail the check [pt_duplicate_id]

- **WHEN** two rows share a tracker ID
- **THEN** `scripts/check-parity.py` exits non-zero

#### Scenario: A Complete row without evidence fails the check [pt_missing_evidence]

- **WHEN** a Complete row has no existing evidence path
- **THEN** `scripts/check-parity.py` exits non-zero

#### Scenario: An unexplained N/A fails the check [pt_na_reason]

- **WHEN** a baseline applicability is N/A and the row gives no reason or source
- **THEN** `scripts/check-parity.py` exits non-zero

#### Scenario: The check is wired into the gates [pt_check_wired]

- **WHEN** `scripts/verify-fast.sh` runs its docs-only fast path or its parallel
  check batch, or the guards CI workflow runs
- **THEN** the path runs `scripts/check-parity.py --self-check` and
  `scripts/check-parity.py`, and a failure fails the gate

## ADDED Requirements

### Requirement: Render reports from the checked tree

The checker SHALL render the headline and category summaries from the validated
capability rows when asked for a report. It SHALL retain the existing counting
rules, show the full-product and in-scope totals, and identify excluded non-goals.
The guards workflow SHALL publish the report from the checked tree to the job
summary for pull requests and pushes to master. The report SHALL identify the
checked revision.

#### Scenario: Independent capability edits combine [pt_combined_report]

- **WHEN** changes to distinct capability rows merge
- **THEN** the rendered totals include both changes and the inventory needs no edit to shared counts or assessment history

#### Scenario: CI shows the checked report [pt_ci_report]

- **WHEN** guards pass on a pull request or push to master
- **THEN** the job summary shows the checked revision, headline, and category summaries using the same renderer available locally
