//! The Fill Path and Stroke Path dialogs' engine side (#1764): the coverage a
//! path fill paints through (subpaths, anti-alias, feather), the fill itself,
//! and the sample runs a painting tool is driven along for a stroke.

use super::imp::STROKE_TOLERANCE;
use super::*;

use super::super::geometry::feathered;
use super::super::layer_codec::{paint_mode_from, rgba_from_argb};
use super::super::paint_tools::fills::{apply, history_source, preset_tile};
use super::super::paths::path;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::path::VectorPath;
use pictura_core::shape::path_coverage;
use pictura_paint::bucket::{self, BucketPaint};
use pictura_paint::healing::RgbaImage;
use pictura_paint::{Alpha, StrokeSample};
use pictura_select::Selection;
use std::sync::Arc;

/// The largest gap between two stroke samples, in document pixels, so a long
/// straight segment still carries a smooth simulated pressure.
const RUN_STEP: f64 = 2.0;

/// `target` cut to the listed subpaths (all of them for an empty list), or
/// `None` when the list names none of them.
pub(super) fn listed(target: &VectorPath, subpaths: &[i32]) -> Option<VectorPath> {
    if subpaths.is_empty() {
        return Some(target.clone());
    }
    let mut out = VectorPath::default();
    out.subpaths = target
        .subpaths
        .iter()
        .enumerate()
        .filter(|(i, _)| subpaths.contains(&(*i as i32)))
        .map(|(_, sp)| sp.clone())
        .collect();
    (!out.subpaths.is_empty()).then_some(out)
}

/// The nonzero coverage a path fill paints through: hard-edged at 50 %
/// without `antialias`, then feathered by `feather` px. `None` when the path
/// encloses nothing.
pub(super) fn fill_coverage(
    target: &VectorPath,
    width: u32,
    height: u32,
    feather: f64,
    antialias: bool,
) -> Option<Vec<u8>> {
    let mut mask = path_coverage(target, width, height);
    if !antialias {
        for v in &mut mask {
            *v = if *v >= 128 { 255 } else { 0 };
        }
    }
    if !mask.iter().any(|&v| v > 0) {
        return None;
    }
    if feather <= 0.0 {
        return Some(mask);
    }
    let shape = Selection {
        width,
        height,
        data: mask.into(),
    };
    Some(
        feathered(shape, feather.min(250.0))
            .data
            .as_slice()
            .to_vec(),
    )
}

/// One run per subpath with at least two points, resampled at most
/// [`RUN_STEP`] apart; a closed subpath's run returns to its first point. With
/// `simulate` the pressure is `sin(π·s/L)` of the arc length, otherwise 1.
// ponytail: CS6's Simulate Pressure curve is undocumented; the sine taper
// approximates it.
pub(super) fn stroke_runs(target: &VectorPath, simulate: bool) -> Vec<Vec<StrokeSample>> {
    target
        .flatten(STROKE_TOLERANCE)
        .into_iter()
        .filter(|(points, _)| points.len() >= 2)
        .map(|(points, _)| {
            let mut dense = vec![(points[0], 0.0)];
            let mut length = 0.0;
            for pair in points.windows(2) {
                let ((ax, ay), (bx, by)) = (pair[0], pair[1]);
                let d = (bx - ax).hypot(by - ay);
                let n = (d / RUN_STEP).ceil().max(1.0) as usize;
                for k in 1..=n {
                    let f = k as f64 / n as f64;
                    dense.push(((ax + (bx - ax) * f, ay + (by - ay) * f), length + d * f));
                }
                length += d;
            }
            dense
                .into_iter()
                .map(|((x, y), s)| {
                    let pressure = if simulate && length > 0.0 {
                        (std::f64::consts::PI * s / length).sin().clamp(0.0, 1.0)
                    } else {
                        1.0
                    };
                    StrokeSample {
                        x: x as f32,
                        y: y as f32,
                        pressure: pressure as f32,
                    }
                })
                .collect()
        })
        .collect()
}

pub(super) fn paths_stroke_runs(view: &PictureView, subpaths: &[i32], simulate: bool) -> Vec<f64> {
    let Some(target) = path(view).and_then(|p| listed(&p, subpaths)) else {
        return Vec::new();
    };
    let mut out = Vec::new();
    for run in stroke_runs(&target, simulate) {
        out.push(run.len() as f64);
        for s in run {
            out.extend([f64::from(s.x), f64::from(s.y), f64::from(s.pressure)]);
        }
    }
    out
}

pub(super) fn paths_history_group_begin(mut view: Pin<&mut PictureView>, label: &QString) -> bool {
    view.as_mut()
        .rust_mut()
        .session
        .begin_history_group(&label.to_string())
}

pub(super) fn paths_history_group_end(mut view: Pin<&mut PictureView>) -> bool {
    let recorded = view.as_mut().rust_mut().session.end_history_group();
    if recorded {
        view.as_mut().changed();
    }
    recorded
}

enum PathPaint {
    Colour(pictura_paint::Rgba),
    Pattern(RgbaImage, i32),
    History(Arc<RgbaImage>),
}

/// The centre of `mask`'s nonzero box, in document pixels.
fn mask_center(mask: &[u8], width: u32) -> (f32, f32) {
    let w = width.max(1) as usize;
    let (mut l, mut t, mut r, mut b) = (usize::MAX, usize::MAX, 0, 0);
    for (i, _) in mask.iter().enumerate().filter(|(_, &v)| v > 0) {
        let (x, y) = (i % w, i / w);
        (l, t, r, b) = (l.min(x), t.min(y), r.max(x), b.max(y));
    }
    ((l + r) as f32 / 2.0, (t + b) as f32 / 2.0)
}

#[allow(clippy::too_many_arguments)]
pub(super) fn paths_fill_with(
    mut view: Pin<&mut PictureView>,
    subpaths: &[i32],
    contents: i32,
    color: u32,
    preset: &[u8],
    script: i32,
    mode: &QString,
    opacity: i32,
    preserve_transparency: bool,
    feather: f64,
    antialias: bool,
) -> bool {
    let Some(target) = path(&view).and_then(|p| listed(&p, subpaths)) else {
        return false;
    };
    let Some((width, height)) = view
        .rust()
        .session
        .doc
        .as_ref()
        .map(|d| (d.width, d.height))
    else {
        return false;
    };
    let Some(mask) = fill_coverage(&target, width, height, feather, antialias) else {
        return false;
    };
    let paint = match contents {
        0 => PathPaint::Colour(rgba_from_argb(color)),
        1 if (0..=5).contains(&script) => match preset_tile(preset) {
            Some(tile) => PathPaint::Pattern(tile, script),
            None => return false,
        },
        2 => match history_source(view.rust()) {
            Some(source) => PathPaint::History(source),
            None => return false,
        },
        _ => return false,
    };
    let center = mask_center(&mask, width);
    let mode = paint_mode_from(&mode.to_string());
    let opacity = opacity.clamp(0, 100) as f32 / 100.0;
    let alpha = if preserve_transparency {
        Alpha::Keep
    } else {
        Alpha::Blend
    };
    let label = if subpaths.is_empty() {
        "Fill Path"
    } else {
        "Fill Subpath"
    };
    let filled = apply(view.as_mut(), label, |doc, layer, t, selection| {
        let paint = match &paint {
            PathPaint::Colour(c) => BucketPaint::Foreground(*c),
            PathPaint::Pattern(tile, 0) => BucketPaint::PatternOffset(tile, t.origin),
            PathPaint::Pattern(tile, script) => {
                BucketPaint::Scripted(tile, *script, t.origin, center)
            }
            PathPaint::History(source) => BucketPaint::PatternOffset(source, t.origin),
        };
        bucket::fill(
            doc,
            layer,
            &t.coverage(&mask),
            paint,
            mode,
            opacity,
            selection,
            alpha,
        )
    });
    if filled {
        view.as_mut().changed();
    }
    filled
}

#[cfg(test)]
mod tests {
    use super::*;

    fn square(target: &mut VectorPath, l: f64, t: f64, r: f64, b: f64) {
        for (x, y) in [(l, t), (r, t), (r, b), (l, b)] {
            target.append_corner(x, y);
        }
        target.close_active_subpath();
        target.finish_editing();
    }

    fn at(mask: &[u8], x: usize, y: usize) -> u8 {
        mask[y * 100 + x]
    }

    #[test]
    fn fill_coverage_keeps_only_listed_subpaths() {
        let mut target = VectorPath::default();
        square(&mut target, 10.0, 10.0, 30.0, 30.0);
        square(&mut target, 60.0, 60.0, 90.0, 90.0);
        let second = listed(&target, &[1]).unwrap();
        let mask = fill_coverage(&second, 100, 100, 0.0, true).unwrap();
        assert_eq!(at(&mask, 20, 20), 0, "the first square is not listed");
        assert_eq!(at(&mask, 75, 75), 255);
        assert!(listed(&target, &[5]).is_none(), "no listed subpath exists");
        assert_eq!(listed(&target, &[]).unwrap().subpaths.len(), 2);
    }

    #[test]
    fn fill_coverage_antialias_off_is_hard() {
        let mut target = VectorPath::default();
        for (x, y) in [(10.0, 10.0), (90.0, 23.0), (37.0, 88.0)] {
            target.append_corner(x, y);
        }
        target.close_active_subpath();
        target.finish_editing();
        let soft = fill_coverage(&target, 100, 100, 0.0, true).unwrap();
        assert!(soft.iter().any(|&v| v > 0 && v < 255), "anti-aliased edge");
        let hard = fill_coverage(&target, 100, 100, 0.0, false).unwrap();
        assert!(hard.iter().all(|&v| v == 0 || v == 255), "aliased edge");
    }

    #[test]
    fn fill_coverage_feather_softens_the_edge() {
        let mut target = VectorPath::default();
        square(&mut target, 20.0, 20.0, 80.0, 80.0);
        let mask = fill_coverage(&target, 100, 100, 5.0, true).unwrap();
        let (centre, edge, outside) = (at(&mask, 50, 50), at(&mask, 20, 50), at(&mask, 5, 50));
        assert!(centre > edge && edge > 0, "{centre} > {edge} > 0");
        assert_eq!(outside, 0, "10+ px outside stays unfilled");
    }

    #[test]
    fn stroke_runs_resample_and_close() {
        let mut target = VectorPath::default();
        square(&mut target, 0.0, 0.0, 25.0, 25.0);
        let runs = stroke_runs(&target, false);
        assert_eq!(runs.len(), 1);
        let run = &runs[0];
        for pair in run.windows(2) {
            let d = (pair[1].x - pair[0].x).hypot(pair[1].y - pair[0].y);
            assert!(d <= 2.0 + 1e-4, "step {d}");
        }
        let (first, last) = (run[0], *run.last().unwrap());
        assert_eq!((first.x, first.y), (last.x, last.y), "back at the start");
    }

    #[test]
    fn stroke_runs_simulate_pressure_tapers() {
        let mut target = VectorPath::default();
        target.append_corner(0.0, 50.0);
        target.append_corner(100.0, 50.0);
        target.finish_editing();
        let run = &stroke_runs(&target, true)[0];
        assert!(run[0].pressure.abs() < 1e-4);
        assert!(run.last().unwrap().pressure.abs() < 1e-4);
        let mid = run.iter().find(|s| (s.x - 50.0).abs() < 1e-3).unwrap();
        assert!((mid.pressure - 1.0).abs() < 1e-4);
        let plain = &stroke_runs(&target, false)[0];
        assert!(plain.iter().all(|s| s.pressure == 1.0));
    }

    #[test]
    fn stroke_runs_keep_only_listed_subpaths() {
        let mut target = VectorPath::default();
        for y in [10.0, 40.0, 70.0] {
            target.append_corner(10.0, y);
            target.append_corner(90.0, y);
            target.finish_editing();
        }
        let runs = stroke_runs(&listed(&target, &[2]).unwrap(), false);
        assert_eq!(runs.len(), 1);
        assert!(runs[0].iter().all(|s| s.y == 70.0));
    }
}
