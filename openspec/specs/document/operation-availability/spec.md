# document/operation-availability Specification

## Purpose
Make operation availability follow the active document's colour mode and depth
and prevent unavailable operations from changing that document.

## Requirements

### Requirement: Filters respect document mode and depth

Filters SHALL be unavailable for Bitmap and Indexed documents. The Filter
Gallery SHALL be unavailable above 8 bits per channel. The built-in CS6 filter
menu SHALL respect the documented 16-bit and 32-bit filter lists and per-filter
mode rules, with Difference Clouds available at 32 bits per the CS6 HDR list.
At 16 bits the documented list contains Liquify, Vanishing Point, Average,
Blur, Blur More, Box Blur, Gaussian Blur, Lens Blur, Motion Blur, Radial Blur,
Surface Blur, Shape Blur, Lens Correction, Add Noise, Despeckle, Dust &
Scratches, Median, Reduce Noise, Fibers, Clouds, Difference Clouds, Lens Flare,
Sharpen, Sharpen Edges, Sharpen More, Smart Sharpen, Unsharp Mask, Emboss, Find
Edges, Solarize, De-Interlace, NTSC Colors, Custom, High Pass, Maximum, Minimum
and Offset. At 32 bits it contains Average, Box Blur, Gaussian Blur, Motion Blur,
Radial Blur, Shape Blur, Surface Blur, Add Noise, Clouds, Difference Clouds,
Lens Flare, Smart Sharpen, Unsharp Mask, De-Interlace, NTSC Colors, Emboss, High
Pass, Maximum, Minimum and Offset. Existing narrower implementation limits
remain in force. Field Blur, Iris Blur, Tilt-Shift, the Blur Gallery workspace,
Oil Paint and Lighting Effects retain their existing depth behavior because
their inferred exclusions are unconfirmed; undocumented extensions likewise
retain their existing behavior.
Unavailable filters SHALL be disabled in controls and refused before preview or
commit, including repeated and recorded operations. Refusal SHALL leave the
document and history unchanged.

#### Scenario: Bitmap and Indexed reject filters [mode_filter_indexed]
- **WHEN** a filter is requested on a Bitmap or Indexed document
- **THEN** its control is unavailable and execution leaves the document and history unchanged

#### Scenario: Filter depth lists [mode_filter_depth]
- **WHEN** the menu is inspected for a 16-bit or 32-bit document
- **THEN** built-in CS6 filters outside the documented list are unavailable

#### Scenario: Filter Gallery requires eight bits [mode_filter_gallery]
- **WHEN** the Filter Gallery is requested on a 16-bit or 32-bit document
- **THEN** it is unavailable and a recorded gallery operation is refused

### Requirement: Destructive filters preserve native channels

A destructive filter whose implementation writes byte channels SHALL refuse a
pixel-layer target with authoritative 16- or 32-bit samples rather than change
the working bytes and leave native samples stale. Adobe depth eligibility SHALL
remain a separate decision; masks and supported non-destructive paths SHALL NOT
be refused solely because the containing document records a high depth.

#### Scenario: Native pixel channels are protected [mode_filter_native]
- **WHEN** an Adobe-eligible destructive filter targets a layer with authoritative 16- or 32-bit samples
- **THEN** the operation is unavailable and leaves native samples, working pixels and history unchanged

### Requirement: Selection commands respect document mode and depth

Magic Wand and Select Grow and Similar SHALL be unavailable in Bitmap and
32-bit documents. Color Range SHALL be unavailable in Bitmap, Indexed and 32-bit
documents. Magnetic Lasso SHALL be unavailable in 32-bit documents; ordinary
Lasso and Polygonal Lasso SHALL remain available. Refused operations SHALL leave
the selection and history unchanged.

#### Scenario: Color based selections are unavailable [mode_selection_color]
- **WHEN** Magic Wand, Grow, Similar or Color Range is invoked in a document for which it is unavailable
- **THEN** the control is unavailable and the selection and history remain unchanged

#### Scenario: Magnetic Lasso at 32 bits [mode_selection_lasso]
- **WHEN** a 32-bit document is active
- **THEN** Magnetic Lasso is unavailable and ordinary and Polygonal Lasso remain available

### Requirement: Healing brushes respect depth

Spot Healing Brush and Healing Brush SHALL be unavailable at 32 bits per
channel, without silently converting the document. Sixteen-bit documents SHALL
not be refused on the basis of an Adobe availability restriction; any existing
implementation limit on native channel support SHALL still apply. Refusal SHALL
leave pixels and history unchanged.

#### Scenario: Healing on high depth documents [mode_healing_depth]
- **WHEN** either healing brush is requested on a 32-bit document
- **THEN** the operation is unavailable and leaves pixels and history unchanged

### Requirement: Adjustment availability follows document context

Direct adjustments SHALL be unavailable in Bitmap and Indexed documents. At
32 bits per channel, direct CS6 adjustment commands SHALL offer only Levels,
Exposure, Hue/Saturation, Channel Mixer and Photo Filter; HDR Toning retains
its existing unconfirmed behavior. In particular Curves
and Shadow/Highlight SHALL be unavailable; the CS6 mask-specific Invert
and Threshold exceptions SHALL remain available for masks. Adjustment-layer
creation SHALL be unavailable in Bitmap and Indexed and at 32 bits in Standard
edition. At 32 bits in Extended edition, it SHALL offer only Levels, Vibrance,
Hue/Saturation, Channel Mixer, Photo Filter and Exposure. Existing native
channel support limits SHALL remain independently enforced.

#### Scenario: Direct and layer adjustment restrictions [mode_adjustment_matrix]
- **WHEN** a direct adjustment or adjustment layer is requested for a restricted document or edition
- **THEN** its control is unavailable and execution leaves the document and history unchanged

#### Scenario: HDR mask adjustment exceptions [mode_adjustment_mask]
- **WHEN** Invert or Threshold is requested for a mask in a 32-bit document
- **THEN** the depth rule does not refuse it solely because the document is 32-bit

### Requirement: Document mode and depth restrict tools

The Gradient tool SHALL be unavailable in Bitmap and Indexed documents and
Paint Bucket SHALL be unavailable in Bitmap and 32-bit documents. The Art
History Brush SHALL be unavailable at 16 and 32 bits. At 32 bits, Red Eye,
Magic Eraser, Background Eraser, Dodge, Burn, Sponge and Patch SHALL also be
unavailable. Existing shipped Color Replacement behavior and unconfirmed
Bitmap/Indexed tool restrictions SHALL be retained. Blur, Sharpen and Smudge
SHALL NOT be disabled solely because a document is 32-bit. Tool invocation
SHALL respect the same decision as the controls and refused operations SHALL
leave the document and history unchanged.

#### Scenario: Tool restrictions are enforced [mode_tool_restrictions]
- **WHEN** one of the restricted tools is selected or invoked in a prohibited mode or depth
- **THEN** the tool is unavailable and document pixels and history are unchanged

#### Scenario: HDR paint modes respect the documented subset [mode_paint_hdr_blend]
- **WHEN** Brush, Pencil or Gradient offers or receives a paint mode in a 32-bit document
- **THEN** the implemented Behind and Clear modes are unavailable and refused, while implemented Normal, Dissolve and Multiply remain eligible and stored settings are preserved

#### Scenario: Supported HDR tools remain available [mode_tool_hdr_supported]
- **WHEN** Blur, Sharpen or Smudge is selected in a 32-bit document
- **THEN** the depth availability rule does not disable the tool

### Requirement: Availability follows the active document

Controls and execution SHALL use the active document's effective colour mode,
depth and edition and update after a document switch or conversion. A refusal
SHALL not silently convert pixels, mutate a selection, alter history, or change
a stored setting. Existing blend-mode authoring restrictions SHALL remain in
force, including preservation of stored unavailable blend modes.

An opened editor or operation SHALL remain bound to its originating document
and SHALL NOT be retargeted to a newly active document. Before preview or commit,
the system SHALL verify that the captured target and context are still valid and
eligible. A job MAY safely commit to its valid originating document after a
switch. Stale or ineligible work and stale modal acceptance SHALL be refused,
without changing either document or its history; established cancellation
semantics SHALL be preserved.

#### Scenario: Captured document remains the target [mode_operation_origin]
- **WHEN** an operation starts on one eligible document and the user switches to another eligible document before the operation completes
- **THEN** the operation never affects the newly active document and a job may commit to its still-valid origin

#### Scenario: Stale operation is refused [mode_operation_stale]
- **WHEN** an opened editor or pending job has a stale or ineligible originating context before preview or acceptance
- **THEN** the work is refused without changing either document or its history, preserving cancellation semantics

#### Scenario: An origin view receives a replacement document [mode_operation_replacement]
- **WHEN** a filter dialog remains open while its view replaces the document with another eligible document
- **THEN** accepting the stale dialog neither commits to nor cancels a preview belonging to the replacement

#### Scenario: Switching active document refreshes availability [mode_switch]
- **WHEN** a user switches from a document where an operation is available to one where it is restricted and back
- **THEN** the control and execution follow the active document at each step

### Requirement: Explicit HDR and healing exceptions

Difference Clouds SHALL be included in the documented 32-bit filter eligibility
list. Healing and Spot Healing SHALL have no Adobe availability exclusion at
16 bits, while their existing native channel support limits remain independent.

#### Scenario: Difference Clouds at 32 bits [mode_difference_clouds_hdr]
- **WHEN** Difference Clouds is requested on a 32-bit document
- **THEN** its documented depth eligibility is allowed, subject to existing target and native support limits

#### Scenario: Healing at 16 bits [mode_healing_sixteen]
- **WHEN** Healing or Spot Healing is requested on a 16-bit document
- **THEN** the Adobe depth rule permits it but existing native execution limits still apply without silent conversion

### Requirement: Selection Save and Load remain available at 32 bits

Document depth SHALL NOT by itself disable Save Selection or Load Selection at
32 bits. Selection coverage and the existing in-memory alpha channel use the
current 8-bit representation; native high-depth alpha storage is a separate
implementation limit.

#### Scenario: Save and load a 32-bit selection [mode_selection_save_load_hdr]
- **WHEN** a selection is saved to a new channel and loaded again on a 32-bit document
- **THEN** the commands are not refused solely for depth and the existing coverage is restored at its supported precision

### Requirement: Lighting Effects requires RGB

Lighting Effects SHALL be unavailable outside RGB documents. Unconfirmed
depth restrictions retain their existing behavior.

#### Scenario: Lighting Effects on retained colour modes [mode_lighting_rgb]
- **WHEN** Lighting Effects is requested on a Grayscale, CMYK or Lab document, including an RGB-backed retained mode
- **THEN** its control and execution refuse it; RGB remains eligible subject to other limits

### Requirement: Smart Sharpen limits HDR advanced controls

At 32 bits the Smart Sharpen Shadow and Highlight controls SHALL be disabled,
and requests with a nonzero Shadow or Highlight Amount SHALL be refused. Basic
Smart Sharpen SHALL retain its existing availability.

#### Scenario: Smart Sharpen advanced controls at 32 bits [mode_smart_sharpen_hdr]
- **WHEN** Smart Sharpen is opened or applied at 32 bits
- **THEN** Shadow and Highlight controls are disabled and nonzero advanced amounts are refused without editing

### Requirement: Preserve blend-mode availability

Existing blend-mode restrictions for Bitmap, Indexed, Lab and 32-bit documents
SHALL remain in effect, and an unavailable stored blend mode SHALL be retained
without allowing it to be newly selected.

#### Scenario: Blend mode restrictions and stored values [mode_blend_existing]
- **WHEN** a document changes between restricted and unrestricted modes or depths
- **THEN** authoring controls follow the existing blend-mode matrix and preserve stored unavailable values

### Requirement: Preserve fill layer availability at high depth

Solid Color, Gradient and Pattern fill-layer creation SHALL remain available at
32 bits in both editions, subject to existing target and native limits.

#### Scenario: Fill layers in 32-bit documents [mode_hdr_fills]
- **WHEN** a 32-bit document creates a supported fill layer in either edition
- **THEN** the adjustment-layer edition and kind restrictions do not block it

### Requirement: Match Color requires RGB

Match Color SHALL be unavailable outside RGB, using the document's effective
mode even when its working pixels are RGB.

#### Scenario: Match Color in non-RGB documents [mode_match_color_rgb]
- **WHEN** Match Color is requested on a Grayscale, CMYK or Lab document
- **THEN** its control and execution refuse without editing or history changes

### Requirement: Shadows/Highlights controls follow mode

The Shadows/Highlights Brightness control SHALL be offered only in Grayscale
documents; the Color Correction control SHALL be offered in colour documents.

#### Scenario: Shadows/Highlights controls on grayscale and RGB [mode_shadow_controls]
- **WHEN** Shadows/Highlights opens on RGB and Grayscale documents
- **THEN** RGB shows Color Correction and Grayscale shows Brightness
