# Design: brightness-contrast-parity

## Measurements

The owner ran `bc-ramp.png` through Photoshop. Every output is a single
per-channel lookup table: the grey ramp predicts all three colour ramps exactly.

- **Legacy** (21 settings, two rounds of probes): contrast scales to
  `s = trunc(255·c/100)`. For `c ≥ 0`, `out = 128 + round((v + b − 128)·255/(255 − s))`;
  for `c < 0` brightness comes after the squeeze,
  `out = 128 + round((v − 128)·(255 + s)/255) + b`. Rounding is half away from
  zero; contrast 100 is a threshold at `v + b ≥ 128`. 0 levels of error on every
  file. The first 7 probes could not tell the order for negative contrast or
  the 255 scale (0/99 is 85×, not 100×); the owner's second round did.
- **Legacy pivot** (third round, the owner's `flower.jpg`, legacy 100/66): the
  128 above is the probe ramp's mean (127.75), not a constant. Through Image >
  Adjustments the stretch pivots at the rounded mean Rec. 601 luma of the
  adjusted pixels: 93 for the whole photo, 73 for a 205×199 selection of its
  dark corner (Rec. 709 would give 77). An adjustment layer over the same photo
  pivots at a fixed 127. With those pivots over 92 % of samples match exactly;
  the rest are JPEG decoder differences magnified by the 2.9× stretch. Pictura
  takes the dialog's pivot over the whole layer, so a preview of a visible
  section matches the commit.
- **Normal brightness** (10 settings): a straight line from black with slope
  exactly `2^(b/110)` (+110 gives 2.000), bending into white. The −b table is
  the inverse of +b within 1 level. Composition is only approximate (75∘75 vs
  150 within 2), so this is not a pure flow. The tail shape matches
  `storytold/photocraft#4722`'s independent finding: a cubic Hermite with end
  slope `1/(1+0.084·b)`, then a power tail once the Hermite would overshoot.
  Their knee (126/255) and slope base (1.375^(b/50)) differ slightly from this
  Photoshop's.
- **Normal contrast** (7 settings): `y − 0.00098·c·sin(2πy)`, within 1 level
  everywhere. A second harmonic adds nothing. −c has the same amplitude as +c.
- **Order**: brightness then contrast (150/100 and −75/50 within 1).

## Curve construction

`pictura-adjust` gains one `bc_curve` module with:

- `legacy_level(v, b, c) -> u8`, exact integer math for 8-bit, plus a float form
  for native depth that uses the same pivot and slope.
- `ModernCurve::new(b, c)`, which holds the brightness parameters and evaluates
  `f(x)` for `x ∈ [0,1]`. Lowering inverts the raised curve by bisection; it
  runs once per 8-bit level, or once per sample on the native path. The native
  path builds a 4097-entry table and interpolates, so a 16-bit image never
  bisects per pixel.

The branch between the Hermite and power tails is decided numerically: the
Hermite tail is sampled at 64 points and must stay in 0…1 and non-decreasing.
This avoids an α ≤ 3 cutoff that sits exactly on +110.

## Representation

In memory a Brightness/Contrast layer's `AdjustmentData` is `CgEd` (the
Photoshop descriptor bytes) for a normal layer, and `brit` for a legacy one, as
Photoshop writes them. A `CgEd` whose `useLegacy` is true (not seen from
Photoshop, but readable) is honoured.

Reader: after the tag loop, a layer whose adjustment is `brit` and whose
unmodelled blocks include `CgEd` takes the `CgEd` as its adjustment and drops
the zeroed `brit`. An unchanged legacy layer re-saves byte-identically.
Writer: an adjustment keyed `CgEd` is written as an 8-byte `brit` (zeroed, or
holding the values when `useLegacy` is true) and then the `CgEd`.

Edits: `brightness` and `contrast` are `DescLong(Brgh/Cntr)` on `CgEd` and
`I16` on `brit`. `useLegacy` rebuilds the block (as Color Lookup's preset does):
on → a `brit` with the values clamped to ±100; off → a `CgEd` with the values
clamped to the normal ranges. Old Pictura `brit` blocks with brightness beyond
±100 decode clamped to ±100.

## GPU

Brightness/Contrast moves from the inline shader (`adj_bc`, now removed) to
the lookup-table route. `adjustment_lut` builds its table from the CPU curve,
so the GPU cannot diverge.

## UI

`AdjustmentControls::load` also applies a slider row's range from the page, so
the Properties panel follows a Use Legacy toggle without a rebuild. The
Image > Adjustments `SliderDialog` gets a `Use Legacy` check for
Brightness/Contrast, placed left of Preview. On toggle it reloads values and
ranges from the page. The 14 px Contrast label indent is removed (this also
aligns Vibrance's labels).

Auto in the dialog: normal mode solves the linear segment for the occupied
range's midpoint (`b = 110·log2(0.5/mid)` below mid-grey, and the inverse curve
above), then derives contrast from the sine's mid slope. Legacy mode shifts the
midpoint to 128 and stretches. Both are approximate; Adobe's Auto fit is
closed.

## Risks

- Brightness/Contrast layers saved by earlier Pictura builds have only `brit`,
  so they now open as legacy (owner decision, matching Photoshop).
- Normal mode is approximate: up to 3 levels at +110/+150, and steep inverse
  tails at −150 differ by up to 2 input levels.
