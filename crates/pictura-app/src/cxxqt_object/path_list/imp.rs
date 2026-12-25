use super::*;

use super::super::geometry::feathered;
use super::super::layer_codec::{combine_mode_from, rgba_from_argb};
use super::super::paint_tools::fills::apply;
use super::super::paths::{active_in, path, vector_mask_layer, ActivePath};
use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::path::{NamedPath, VectorPath};
use pictura_core::shape::path_coverage;
use pictura_paint::bucket::{self, BucketPaint};
use pictura_paint::spacing::SpacingMode;
use pictura_paint::{paint_stroke, Alpha, PaintMode, StrokeConfig, StrokeSample};
use pictura_select::Selection;
use std::borrow::Cow;

/// Flattening tolerance for Stroke Path's brush samples, in document pixels.
pub(super) const STROKE_TOLERANCE: f64 = 0.25;

pub(super) fn saved_index(view: &PictureView, i: i32) -> Option<usize> {
    let count = view.rust().session.doc.as_ref()?.saved_paths.len();
    usize::try_from(i).ok().filter(|&i| i < count)
}

pub(super) fn commit(mut view: Pin<&mut PictureView>, label: &str) {
    view.as_mut().edit(label, |_| Edit::Meta);
}

pub(super) fn paths_saved_count(view: &PictureView) -> i32 {
    view.rust()
        .session
        .doc
        .as_ref()
        .map_or(0, |doc| doc.saved_paths.len() as i32)
}

pub(super) fn paths_saved_name(view: &PictureView, i: i32) -> QString {
    saved_index(view, i)
        .and_then(|i| {
            Some(
                view.rust().session.doc.as_ref()?.saved_paths[i]
                    .name
                    .clone(),
            )
        })
        .map_or_else(QString::default, |name| QString::from(name.as_str()))
}

pub(super) fn paths_has_work_path(view: &PictureView) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| !doc.work_path.is_empty())
}

pub(super) fn paths_active(view: &PictureView) -> i32 {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return -2;
    };
    match active_in(doc, rust.paths.active()) {
        ActivePath::None => -2,
        ActivePath::Work if doc.work_path.is_empty() => -2,
        ActivePath::Work => -1,
        ActivePath::Saved(i) => i as i32,
        ActivePath::VectorMask if vector_mask_layer(rust).is_some() => -4,
        ActivePath::VectorMask => -2,
    }
}

pub(super) fn paths_vector_mask_name(view: &PictureView) -> QString {
    let rust = view.rust();
    vector_mask_layer(rust)
        .and_then(|path| pictura_render::resolve_path(rust.session.doc.as_ref()?, &path))
        .map_or_else(QString::default, |layer| QString::from(layer.name.as_str()))
}

pub(super) fn paths_set_active(mut view: Pin<&mut PictureView>, i: i32) -> bool {
    let active = match i {
        -2 => ActivePath::None,
        -1 if paths_has_work_path(&view) => ActivePath::Work,
        -4 if vector_mask_layer(view.rust()).is_some() => ActivePath::VectorMask,
        -4 => return false,
        _ => match saved_index(&view, i) {
            Some(i) => ActivePath::Saved(i),
            None => return false,
        },
    };
    if view
        .rust()
        .session
        .live
        .transform()
        .is_some_and(|session| session.path_transform.is_some())
    {
        view.as_mut().cancel_transform();
    }
    {
        let mut rust = view.as_mut().rust_mut();
        if rust.session.doc.is_none() {
            return false;
        }
        rust.paths.set_on_layer(false);
        rust.paths.set_active(active);
        rust.paths.set_editing(None);
        // Switching rows ends any drawing session, so the Pen starts a new
        // component rather than extending the last one.
        if let Some(doc) = rust.session.doc.as_mut() {
            doc.work_path.finish_editing();
            doc.saved_paths
                .iter_mut()
                .for_each(|p| p.path.finish_editing());
        }
    }
    view.as_mut().changed();
    true
}

/// Flattening tolerance for [`paths_outline`] thumbnails, in document pixels.
pub(super) const OUTLINE_TOLERANCE: f64 = 1.0;

pub(super) fn paths_outline(view: &PictureView, i: i32) -> Vec<f64> {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return Vec::new();
    };
    let target = match i {
        -1 => &doc.work_path,
        -4 => {
            let mask = vector_mask_layer(view.rust())
                .and_then(|path| pictura_render::resolve_path(doc, &path))
                .and_then(|layer| pictura_render::vector_mask_paths(layer, doc.width, doc.height));
            let mut outline = VectorPath::default();
            for subpath in mask.unwrap_or_default() {
                outline.add_subpath(subpath);
            }
            return flat_outline(&outline);
        }
        _ => match saved_index(view, i) {
            Some(i) => &doc.saved_paths[i].path,
            None => return Vec::new(),
        },
    };
    flat_outline(target)
}

pub(super) fn flat_outline(target: &VectorPath) -> Vec<f64> {
    let mut out = Vec::new();
    for (points, _) in target.flatten(OUTLINE_TOLERANCE) {
        out.push(points.len() as f64);
        out.extend(points.into_iter().flat_map(|(x, y)| [x, y]));
    }
    out
}

/// `"Path <n>"` for the smallest `n` not already taken.
pub(super) fn next_name(names: &[NamedPath]) -> String {
    (1..)
        .map(|n| format!("Path {n}"))
        .find(|name| names.iter().all(|p| &p.name != name))
        .expect("an unbounded range has a free name")
}

pub(super) fn paths_next_name(view: &PictureView) -> QString {
    let names = view
        .rust()
        .session
        .doc
        .as_ref()
        .map_or(&[][..], |doc| &doc.saved_paths[..]);
    QString::from(next_name(names).as_str())
}

/// Append `path` as a saved path named `name` (or the next default), make it
/// active, and record `label`. Its index, or -1 without a document.
pub(super) fn push_saved(
    mut view: Pin<&mut PictureView>,
    name: &QString,
    path: VectorPath,
    label: &str,
) -> i32 {
    let index = {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return -1;
        };
        let name = match name.to_string().trim() {
            "" => next_name(&doc.saved_paths),
            name => name.to_string(),
        };
        doc.saved_paths.push(NamedPath { name, path });
        let index = doc.saved_paths.len() - 1;
        rust.paths.set_active(ActivePath::Saved(index));
        index
    };
    commit(view, label);
    index as i32
}

pub(super) fn paths_new(view: Pin<&mut PictureView>, name: &QString) -> i32 {
    push_saved(view, name, VectorPath::default(), "New Path")
}

pub(super) fn paths_save_work(mut view: Pin<&mut PictureView>, name: &QString) -> i32 {
    if !paths_has_work_path(&view) {
        return -1;
    }
    let mut work = {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return -1;
        };
        std::mem::take(&mut doc.work_path)
    };
    work.finish_editing();
    push_saved(view, name, work, "Save Path")
}

pub(super) fn paths_rename(mut view: Pin<&mut PictureView>, i: i32, name: &QString) -> bool {
    let name = name.to_string().trim().to_string();
    let Some(i) = saved_index(&view, i) else {
        return false;
    };
    {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        if name.is_empty() || doc.saved_paths[i].name == name {
            return false;
        }
        let old = std::mem::replace(&mut doc.saved_paths[i].name, name.clone());
        if let Some(clip) = doc.clipping_path.as_mut().filter(|clip| clip.name == old) {
            clip.name = name;
        }
    }
    commit(view, "Rename Path");
    true
}

pub(super) fn paths_duplicate(mut view: Pin<&mut PictureView>, i: i32, name: &QString) -> i32 {
    let Some(i) = saved_index(&view, i) else {
        return -1;
    };
    let copy = {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return -1;
        };
        let mut copy = doc.saved_paths[i].clone();
        copy.name = match name.to_string().trim() {
            "" => format!("{} copy", copy.name),
            name => name.to_string(),
        };
        copy.path.finish_editing();
        doc.saved_paths.insert(i + 1, copy);
        rust.paths.set_active(ActivePath::Saved(i + 1));
        i + 1
    };
    commit(view, "Duplicate Path");
    copy as i32
}

pub(super) fn paths_delete(mut view: Pin<&mut PictureView>, i: i32) -> bool {
    let saved = saved_index(&view, i);
    if saved.is_none() && !(i == -1 && paths_has_work_path(&view)) {
        return false;
    }
    {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        match saved {
            Some(i) => {
                let gone = doc.saved_paths.remove(i).name;
                if doc.clipping_path.as_ref().is_some_and(|clip| {
                    clip.name == gone && doc.saved_paths.iter().all(|p| p.name != gone)
                }) {
                    doc.clipping_path = None;
                }
            }
            None => doc.work_path = VectorPath::default(),
        }
        rust.paths.set_active(ActivePath::None);
    }
    commit(view, "Delete Path");
    true
}

/// The targeted path's coverage, or `None` when it encloses nothing.
pub(super) fn coverage(view: &PictureView) -> Option<Vec<u8>> {
    let target = path(view)?;
    let doc = view.rust().session.doc.as_ref()?;
    let mask = path_coverage(&target, doc.width, doc.height);
    mask.iter().any(|&v| v > 0).then_some(mask)
}

pub(super) fn paths_fill(mut view: Pin<&mut PictureView>, foreground: u32) -> bool {
    let Some(mask) = coverage(&view) else {
        return false;
    };
    let paint = BucketPaint::Foreground(rgba_from_argb(foreground));
    let filled = apply(view.as_mut(), "Fill Path", |doc, layer, t, selection| {
        bucket::fill(
            doc,
            layer,
            &t.coverage(&mask),
            paint,
            PaintMode::Normal,
            1.0,
            selection,
            Alpha::Blend,
        )
    });
    if filled {
        view.as_mut().changed();
    }
    filled
}

/// One brush sample list per subpath with at least two points (a closed
/// subpath's flattening already returns to its first point).
pub(super) fn stroke_samples(target: &VectorPath) -> Vec<Vec<StrokeSample>> {
    target
        .flatten(STROKE_TOLERANCE)
        .into_iter()
        .filter(|(points, _)| points.len() >= 2)
        .map(|(points, _)| {
            points
                .into_iter()
                .map(|(x, y)| StrokeSample {
                    x: x as f32,
                    y: y as f32,
                    pressure: 1.0,
                })
                .collect()
        })
        .collect()
}

// ponytail: Stroke Path paints with a round brush from the given settings,
// not CS6's choice of any painting tool, and (like Kooka's brush strokes)
// ignores the selection.
pub(super) fn paths_stroke(
    mut view: Pin<&mut PictureView>,
    foreground: u32,
    diameter: i32,
    hardness: i32,
    opacity: i32,
    flow: i32,
    spacing: i32,
) -> bool {
    let Some(target) = path(&view) else {
        return false;
    };
    let runs = stroke_samples(&target);
    if runs.is_empty() {
        return false;
    }
    let cfg = StrokeConfig {
        color: rgba_from_argb(foreground),
        diameter: diameter.clamp(1, 5000) as u32,
        hardness: hardness.clamp(0, 100) as u8,
        opacity: opacity.clamp(0, 100) as u8,
        flow: flow.clamp(0, 100) as u8,
        spacing: SpacingMode::Fixed(spacing.clamp(1, 1000) as u16),
        ..StrokeConfig::default()
    }
    .sanitized();
    let stroked = apply(view.as_mut(), "Stroke Path", |doc, layer, t, _selection| {
        let (ox, oy) = (t.origin.0 as f32, t.origin.1 as f32);
        runs.iter().fold(None, |dirty, samples| {
            // A mask's document sits at its rectangle, so a path drawn in
            // document space moves by the target's origin.
            let local: Cow<[StrokeSample]> = if t.is_mask {
                Cow::Owned(
                    samples
                        .iter()
                        .map(|s| StrokeSample {
                            x: s.x - ox,
                            y: s.y - oy,
                            pressure: s.pressure,
                        })
                        .collect(),
                )
            } else {
                Cow::Borrowed(samples.as_slice())
            };
            match paint_stroke(doc, layer, &cfg, &local) {
                Some(rect) => Some(dirty.map_or(rect, |d| d.union(rect))),
                None => dirty,
            }
        })
    });
    if stroked {
        view.as_mut().changed();
    }
    stroked
}

pub(super) fn paths_stroke_magnetic(
    mut view: Pin<&mut PictureView>,
    foreground: u32,
    diameter: i32,
    hardness: i32,
    opacity: i32,
    flow: i32,
    spacing: i32,
) -> bool {
    let Some(restore) = view.as_mut().rust_mut().session.live.take_path() else {
        return false;
    };
    let stroked = paths_stroke(
        view.as_mut(),
        foreground,
        diameter,
        hardness,
        opacity,
        flow,
        spacing,
    );
    view.as_mut().rust_mut().session.live.set_path(restore);
    stroked
}

pub(super) fn paths_make_selection(
    mut view: Pin<&mut PictureView>,
    feather: f64,
    mode: &QString,
) -> bool {
    let Some(mask) = coverage(&view) else {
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
    let shape = feathered(
        Selection {
            width,
            height,
            data: mask.into(),
        },
        feather,
    );
    let mode = combine_mode_from(&mode.to_string());
    view.as_mut()
        .apply_selection_labeled(shape, mode, "Make Selection")
}

pub(super) fn paths_make_work_path(mut view: Pin<&mut PictureView>, tolerance: f64) -> bool {
    if view.rust().session.read_only() {
        return false;
    }
    let traced = match view.rust().session.selection.as_ref() {
        Some(selection) => pictura_select::trace_path(selection, tolerance),
        None => return false,
    };
    if traced.subpaths.is_empty() {
        return false;
    }
    {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        doc.work_path = traced;
        rust.paths.set_active(ActivePath::Work);
        rust.paths.set_on_layer(false);
        rust.paths.set_editing(None);
        // CS6 drops the selection; Select > Reselect brings it back.
        if let Some(previous) = rust.session.take_selection() {
            rust.session.deselected_selection = Some(previous);
        }
    }
    commit(view, "Make Work Path");
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    fn named(name: &str) -> NamedPath {
        NamedPath {
            name: name.to_string(),
            path: VectorPath::default(),
        }
    }

    #[test]
    fn next_name_takes_the_first_free_number() {
        assert_eq!(next_name(&[]), "Path 1");
        assert_eq!(next_name(&[named("Path 1"), named("Path 3")]), "Path 2");
        assert_eq!(next_name(&[named("Outline")]), "Path 1");
    }

    #[test]
    fn flat_outline_prefixes_each_subpath_with_its_point_count() {
        let mut target = VectorPath::default();
        for (x, y) in [(0.0, 0.0), (4.0, 0.0), (4.0, 4.0)] {
            target.append_corner(x, y);
        }
        target.close_active_subpath();
        target.finish_editing();
        target.append_corner(9.0, 9.0);
        target.finish_editing();
        assert_eq!(
            flat_outline(&target),
            vec![4.0, 0.0, 0.0, 4.0, 0.0, 4.0, 4.0, 0.0, 0.0, 1.0, 9.0, 9.0],
            "a closed subpath ends on its first point once"
        );
    }

    #[test]
    fn stroke_samples_close_a_closed_subpath_and_skip_lone_anchors() {
        let mut target = VectorPath::default();
        for (x, y) in [(0.0, 0.0), (10.0, 0.0), (10.0, 10.0)] {
            target.append_corner(x, y);
        }
        target.close_active_subpath();
        target.finish_editing();
        target.append_corner(30.0, 30.0);
        target.finish_editing();
        let runs = stroke_samples(&target);
        assert_eq!(runs.len(), 1, "a one-anchor subpath has nothing to stroke");
        let run = &runs[0];
        assert_eq!((run[0].x, run[0].y), (0.0, 0.0));
        let last = run.last().unwrap();
        assert_eq!((last.x, last.y), (0.0, 0.0), "closed back to the start");
    }
}
