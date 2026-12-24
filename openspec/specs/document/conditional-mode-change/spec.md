# Conditional Mode Change Specification

## Purpose

Enable actions to convert documents only when their current mode matches a recorded source set.

## Requirements

### Requirement: Record a conditional mode change

File > Automate > Conditional Mode Change SHALL provide a source-mode set (initially all modes Bitmap through Lab) and a target mode, and record them as one action step. It SHALL be distinct from Insert Conditional.

#### Scenario: Record settings [cm_record]
- **WHEN** a user records an action and accepts a conditional mode change with selected source modes and a target
- **THEN** the action contains one step preserving that source set and target

### Requirement: Evaluate at playback

Playback SHALL evaluate the recorded source set against the active document's current mode. On a match it SHALL use the target mode's normal conversion executor; on a non-match it SHALL continue without conversion. A same-mode match SHALL do nothing. Missing documents, unsupported targets, and unavailable conversions SHALL stop playback with an error and leave the document unchanged. Bitmap, Indexed, Grayscale, RGB, CMYK, Lab and Multichannel use their existing conversion paths; Indexed uses the normal dialog defaults, including transparency and choosing Exact when available. Duotone is unsupported. Persistence uses a private versioned event and does not claim Adobe interchange compatibility.

#### Scenario: Matching mode [cm_match]
- **WHEN** a recorded step is played on a document whose mode is in its source set
- **THEN** it invokes the target-mode conversion

#### Scenario: Nonmatching mode [cm_skip]
- **WHEN** a recorded step is played on a document whose mode is outside its source set
- **THEN** the document mode is unchanged and playback continues

#### Scenario: Saved action retains settings [cm_roundtrip]
- **WHEN** an action containing this step is saved, reopened, and played
- **THEN** the recorded source set and target are retained and playback applies the same condition and conversion

#### Scenario: Conversion failure [cm_failure]
- **WHEN** a matching step cannot convert the document to its target
- **THEN** playback reports an error and leaves the document unchanged

#### Scenario: Same target mode [cm_same]
- **WHEN** a matching step targets the document's current mode
- **THEN** playback continues without modifying the document

#### Scenario: Missing document [cm_no_document]
- **WHEN** the step plays with no active document
- **THEN** playback stops with an error

#### Scenario: Facts change between steps [cm_refreshed]
- **WHEN** an earlier step changes the document mode before the conditional step plays
- **THEN** the conditional evaluates the updated mode

#### Scenario: Dedicated mode dispatch [cm_special]
- **WHEN** matching steps target Bitmap, Indexed and Multichannel on documents eligible for each conversion
- **THEN** each uses its corresponding mode conversion path

#### Scenario: Invocation outside recording [cm_not_recording]
- **WHEN** Conditional Mode Change is invoked with no recording active
- **THEN** no action is changed

#### Scenario: Indexed conversion preserves transparency [cm_indexed_transparency]
- **WHEN** a matching conditional step converts a transparent RGB document to Indexed Color
- **THEN** the default conversion retains transparency
