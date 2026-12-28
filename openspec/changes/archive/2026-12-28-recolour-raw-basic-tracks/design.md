## Context

`AcrSlider` paints an evenly spaced colour ramp, then a translucent accent fill from the neutral value to the pointer. Six Basic sliders had no ramp and fell back to a faint panel-coloured one.

## Decisions

- **Fixed colours, not theme tokens.** The colours say what the control does to the photo, so they stay the same in every theme, as the existing ramps do.
- **Dashes are a slider option.** A colour ramp cannot express hard-edged dashes. They are 3 px wide, alternate black and white, and fade in from the middle. The fade was confirmed for the issue.
- **The spectrum fills the right half.** Gray stops up to the middle and seven hue stops after it need no new ramp code. The layout was confirmed for the issue.
- **No accent fill on these tracks.** It would tint the new colours as soon as a value changes. The pointer and the signed value already show the setting. Removing it was confirmed for the issue.

## Risks / Trade-offs

- The dark gray start is close to the panel colour in the Business Class theme. The track outline still marks its edge.
