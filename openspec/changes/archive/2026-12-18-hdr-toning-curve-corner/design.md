# Design

## Curve representation

The curve crosses the bridge as the widget's own 256 normalised samples
(`CurveWidget::normalizedSamples`), not as control points. The engine
interpolates linearly between samples, so the drawn curve and the applied
curve cannot disagree, and the spline lives only in the widget. An identity
curve is sent as an empty slice and becomes `curve: None`, which skips the
remap entirely (existing digests stay unchanged).

`HdrToningParams.curve: Option<[f32; 256]>` keeps the type `Copy`.

## EV axis (approximated)

`ToningAxis::of(lums)` takes `min_ev = floor(log2(max(min_lum, 2^-12)))` and
`max_ev = ceil(log2(max(max_lum, 2^-12)))`, widened to at least 1 EV. Whole
EV bounds put a red tick at each end and at every EV between. The floor
keeps black pixels from stretching the axis without bound
(`ponytail:` a single near-black pixel still widens the axis to −12 EV; CS6's
exact axis bounds are unknown).

For a pixel with luminance `l`: `t = (log2(max(l, floor)) − min_ev) / span`,
`t' = curve(t)`, `gain = 2^(min_ev + t'·span) / max(l, floor)`, and every
colour channel is multiplied by `gain` before the base/detail split. The
8-bit filter applies the gain as a pre-pass on the u8 planes (rounded and
clamped, `ponytail:` 8-bit headroom), skipping transparent pixels. The f32
path applies it to the unclamped samples.

## Histogram source

`hdr_toning_histogram(view)` returns `[min_ev, max_ev, 256 bins]`. A 32-bit
document reads the same source samples `convert_depth` tone-maps; any other
depth reads the 8-bit composite (HDR Toning needs a flat document). The
dialogs call it in their constructor, before the first preview, so the
histogram is the original image's, as CS6 documents.

## Corner

`CurveWidget` keeps `corners_` parallel to `points_`; `interpolate()` sorts
both together, so a drag that reorders points keeps each flag on its point.
The spline is evaluated per run of points between corners (each run's ends
use one-sided slopes), so a corner point is a cusp and its neighbours stay
smooth. Endpoints never carry a flag. Merge to HDR's old whole-curve
`toneCorner: true` maps to every interior point being a corner, which is
the same piecewise-linear curve.

## Shared page

`HdrToningCurvePage(prefix)` owns the curve, the Input/Output percentages,
Corner and Reset; object names are `<prefix>ToneCurve`, `<prefix>CurveInput`,
`<prefix>CurveOutput`, `<prefix>CurveCorner`, `<prefix>CurveReset`, so Merge
to HDR keeps its `hdrMerge…` names. Corner is enabled only while an interior
point is selected and shows that point's flag.
