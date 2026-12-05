//! Picking layer-backed outlines independently of the active document path.

use super::*;

fn hit_subpaths(
    paths: &[pictura_core::path::Subpath],
    x: f64,
    y: f64,
    radius: f64,
) -> Option<usize> {
    paths
        .iter()
        .rposition(|path| {
            if path.points.len() == 1 {
                let (ax, ay) = path.points[0].anchor;
                (x - ax).hypot(y - ay) <= radius
            } else {
                path.flattened(0.25)
                    .nearest(x, y)
                    .is_some_and(|(_, d)| d <= radius)
            }
        })
        .or_else(|| {
            paths
                .iter()
                .rposition(|path| path.flattened(0.25).contains(x, y))
        })
}

pub(in crate::cxxqt_object::paths) fn path_selection_hit(
    view: &PictureView,
    x: f64,
    y: f64,
    radius: f64,
) -> i32 {
    path(view)
        .and_then(|path| path.component_range(hit_subpaths(&path.subpaths, x, y, radius)?))
        .map(|range| range.start)
        .map_or(-1, |index| index as i32)
}

fn eligible(doc: &Document, target: &str, layer: &pictura_core::Layer) -> bool {
    pictura_render::is_visible_in_panel(doc, target)
        && !pictura_core::layer_move_locked(layer)
        && !pictura_core::layer_pixel_locked(layer)
}

pub(in crate::cxxqt_object::paths) fn path_secondary_shape_overlay_points(
    view: &PictureView,
) -> Vec<f64> {
    let rust = view.rust();
    let selected = rust.layer_target.selected();
    if !rust.path_on_layer || selected.len() < 2 {
        return Vec::new();
    }
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    let focused = layer_target(rust);
    let mut fields = Vec::new();
    for target in selected {
        if focused.as_deref() == Some(target.as_str()) {
            continue;
        }
        let Some(layer) = pictura_render::resolve_path(doc, target).filter(|layer| {
            pictura_render::is_shape_layer(layer)
                && eligible(doc, target, layer)
                && super::merge_components::mask_rewrite_safe(layer, doc.width, doc.height)
        }) else {
            continue;
        };
        if let Some(paths) = pictura_render::layer_shape_paths(layer, doc.width, doc.height) {
            append_overlay_points(&mut fields, &paths);
        }
    }
    fields
}

pub(in crate::cxxqt_object::paths) fn path_selection_target_editable(view: &PictureView) -> bool {
    let rust = view.rust();
    if rust.session.read_only() {
        return false;
    }
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    layer_target(rust).is_none_or(|target| {
        pictura_render::resolve_path(doc, &target).is_some_and(|layer| {
            if layer_type_path(layer).is_some() {
                pictura_render::is_visible_in_panel(doc, &target)
                    && !pictura_core::layer_move_locked(layer)
            } else {
                eligible(doc, &target, layer)
                    && super::merge_components::mask_rewrite_safe(layer, doc.width, doc.height)
            }
        })
    })
}

pub(in crate::cxxqt_object) fn path_editable_shape_layer(view: &PictureView) -> bool {
    let rust = view.rust();
    if rust.session.read_only() {
        return false;
    }
    let Some((doc, target)) = rust.session.doc.as_ref().zip(rust.layer_target.single()) else {
        return false;
    };
    pictura_render::resolve_path(doc, target).is_some_and(|layer| {
        pictura_render::is_shape_layer(layer)
            && eligible(doc, target, layer)
            && super::merge_components::mask_rewrite_safe(layer, doc.width, doc.height)
    })
}

pub(in crate::cxxqt_object::paths) fn path_pick_shape_layer(
    view: &PictureView,
    x: f64,
    y: f64,
    radius: f64,
    all: bool,
) -> QString {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return QString::default();
    };
    pictura_render::flatten_rows(doc)
        .into_iter()
        .map(|(target, _)| target)
        .filter(|target| all || rust.layer_target.selected().contains(target))
        .find(|target| {
            let Some(layer) = pictura_render::resolve_path(doc, target) else {
                return false;
            };
            pictura_render::is_shape_layer(layer)
                && eligible(doc, target, layer)
                && pictura_render::layer_shape_paths(layer, doc.width, doc.height)
                    .is_some_and(|paths| hit_subpaths(&paths, x, y, radius).is_some())
                && super::merge_components::mask_rewrite_safe(layer, doc.width, doc.height)
        })
        .map_or_else(QString::default, |target| QString::from(target.as_str()))
}

pub(in crate::cxxqt_object::paths) fn path_focus_shape_layer(
    mut view: Pin<&mut PictureView>,
    layer: &QString,
    extend: bool,
) {
    let layer = layer.to_string();
    if layer.is_empty() {
        return;
    }
    let selected = if extend {
        let mut selected = view.rust().layer_target.selected().to_vec();
        selected.push(layer.clone());
        selected
    } else {
        vec![layer.clone()]
    };
    if super::super::super::layer_target_bridge::update_layer_selection(
        view.as_mut(),
        selected,
        Some(layer),
    ) {
        view.as_mut().changed();
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn nearby_open_component_precedes_an_enclosing_interior() {
        let point = |x, y| PathPoint {
            anchor: (x, y),
            in_handle: None,
            out_handle: None,
            smooth: false,
        };
        let line = pictura_core::path::Subpath {
            operation: Default::default(),
            points: vec![point(2.0, 5.0), point(8.0, 5.0)],
            closed: false,
        };
        let square = pictura_core::path::Subpath {
            operation: Default::default(),
            points: vec![
                point(0.0, 0.0),
                point(10.0, 0.0),
                point(10.0, 10.0),
                point(0.0, 10.0),
            ],
            closed: true,
        };
        assert_eq!(hit_subpaths(&[line, square], 5.0, 5.0, 0.5), Some(0));
    }
}
