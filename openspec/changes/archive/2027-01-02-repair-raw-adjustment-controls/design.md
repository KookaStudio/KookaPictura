# Design

## Context

The dialog shares one AcrSettings map. Basic Auto currently calls resetBasic. The Detail and Effects stages consume only some stored values. The Lens slider permits overlapping pointers. The parameter graph receives histogram bins and split positions, while the CPU curve uses a nonlinear response.

## Goals / Non-Goals

Preserve the supplied Basic, Lens and Curve layouts and the existing tab order. Keep the CPU default render byte-identical and deterministic. Use original approximations of closed algorithms. This change excludes file workflow and local adjustment tools.

## Decisions

- Use the captured opening preview for luminance statistics so repeated Auto clicks do not feed a prior result back into analysis. Limit writes to global tone settings. Derive controls from robust percentiles and protect empty or transparent input.
- Keep panel comparison local to each adjustment panel using its existing list of keys. Remember missing keys separately from explicit zeroes. Replacing the complete settings or editing a bypassed panel discards the affected saved copy. A whole-map restore would undo other panels.
- Apply radius interpolation, luminance edge weighting and locally filtered chroma in the shared CPU stage. Keep supporting parameters inactive at zero parent strength. Vary deterministic grain correlation and irregularity, and use shape-dependent falloff with distinct highlight, color and overlay blends. Existing alpha planes stay untouched.
- Use the adjustment response for the plotted parametric curve. Update it when parameters, splits or the settings map change. Keep the existing HSL checkbox and switch the visible controls between color and grayscale. Generate temporary saturated preview text from a copy during Alt interaction. The canonical settings remain available for saving or applying.
- Separate a programmatic range reload from a user edit. Respect [Adobe’s ten-unit gap and interval drag](https://helpx.adobe.com/camera-raw/desktop/using/correct-lens-distortions-camera-raw.html) when editing. Preserve existing narrow pairs on load. Clamp a translated interval as a unit at the bounds.

## Risks / Trade-offs

- Existing documents can change visually when previously ignored nonzero parameters become active. Exercise representative seeded fixtures at both neutral and active strengths.
- Temporary state can outlive a pointer gesture. Clear preview overrides on modifier release, interaction end and focus loss.
- Narrow legacy ranges can overlap visually. Keep both endpoint fields independently editable and include keyboard tests.

## Source and compatibility decisions

Use a versioned local JSON file with a name and normalized RGB gains for a creative look, or lens maker, model and correction coefficients for a lens. Store all effective coefficients with the settings to preserve replay without access to the file. The file picker and panel labels identify Pictura profiles. These are independent approximations with no Adobe DCP/LCP claim. Use the opening preview for WB and orientation statistics. Keep native kelvin and rendered relative temperature separate. Keep existing keys and add optional controls to the typed model, descriptor, text and XMP routes. Select process behavior using the existing year convention.

## Local profile format and processing limits

Profiles are UTF-8 JSON objects up to 64 KiB. A creative look uses `{"version":1,"name":"Warm","rgb":[120,100,90]}`. The three integer gains range from 0 to 200 percent. A lens uses `{"version":1,"make":"Example","model":"35mm","name":"Normal","distortion":-20,"vignette":15}`. The name is optional for a lens. Distortion and vignette are signed integer percentages between -100 and 100. A native lens can be selected by make, model and profile, or by matching model and maker against supplied metadata. These single-term corrections have no focal-length or aperture interpolation. The general Lens Correction filter's lensfun database models use different units and calibration data.

The profile menu previews 100 percent RGB gains. Process variants use different tone-recovery strengths in the shared Basic stage. Upright fits dominant edges or supplied lines and saves the solved transform. Flat images and scenes without suitable lines can yield no correction. No Adobe profile library, binary profile reader or Adobe pixel oracle is included. The separate Image Processor retains its conservative policy for perspective settings.
