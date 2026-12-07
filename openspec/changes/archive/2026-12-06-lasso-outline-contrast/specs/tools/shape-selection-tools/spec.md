# Spec Delta

## ADDED Requirements

### Requirement: Adaptive live lasso outline contrast

While the Lasso, Polygonal Lasso, or Magnetic Lasso draws its live preview, the
canvas SHALL choose the outline colours locally from the displayed image
underneath the trace. The solid base of the marching-ants outline SHALL be
near-white over dark pixels, near-black over light pixels, black or white over
low-saturation pixels using the stronger contrast, and a complementary-hue
colour over saturated midtones. Where the preview is dashed, the animated dash
SHALL contrast with the local base. The outline SHALL keep its existing style:
the Lasso and Magnetic Lasso keep their animated marching-ants dash, the
Polygonal Lasso keeps its solid band, and the outline SHALL remain aligned with
the gesture through zoom and pan. Marquee, patch, and
content-aware-move previews SHALL keep their current fixed outline. Completing
or cancelling a lasso gesture SHALL produce the same selection and history
result as before the change.

#### Scenario: A dark background gets a near-white base [lst_adaptive_dark]

- **WHEN** the displayed pixels under a live lasso trace are about 0–33 %
  luminosity
- **THEN** the solid base of that part of the outline is near-white and the
  animated dash is near-black

#### Scenario: A light background gets a near-black base [lst_adaptive_light]

- **WHEN** the displayed pixels under a live lasso trace are about 67–100 %
  luminosity
- **THEN** the solid base of that part of the outline is near-black and the
  animated dash is near-white

#### Scenario: Muted and mid-grey pixels use a neutral stroke [lst_adaptive_muted]

- **WHEN** the displayed pixels under a live lasso trace are low-saturation,
  including mid-grey
- **THEN** the base is black or white, whichever contrasts more strongly with
  the displayed pixel, and it is not a coloured hue

#### Scenario: A saturated midtone gets a complementary hue [lst_adaptive_saturated]

- **WHEN** the displayed pixels under a live lasso trace are saturated and about
  34–66 % luminosity
- **THEN** the base uses a complementary hue to the displayed pixel and the dash
  is black or white, whichever contrasts more strongly with that base

#### Scenario: One trace adapts along its length [lst_adaptive_trace]

- **WHEN** one continuous lasso trace crosses dark, light, mid-grey, muted, and
  saturated regions
- **THEN** each part of the drawn outline uses the colours chosen for the
  displayed pixels beneath that part, including within one long straight
  segment

#### Scenario: Only lasso previews adapt [lst_adaptive_scope]

- **WHEN** the Rectangular Marquee, Elliptical Marquee, Patch, or
  content-aware-move tool draws a live selection preview
- **THEN** that preview keeps the fixed white-base/black-dash outline and does
  not sample the image for local colours

#### Scenario: Commit and cancel are unchanged [lst_adaptive_commit]

- **WHEN** a lasso gesture is completed or cancelled while the adaptive preview
  is showing
- **THEN** the committed selection, combine mode, feather, anti-aliasing, and
  history state are the same as without the adaptive preview, and the preview
  state is cleared
