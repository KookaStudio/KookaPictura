use super::*;
use crate::cxxqt_object::paths;
use pictura_core::path::{append_component, PathOperation};

pub(in crate::cxxqt_object::shapes) fn shape_append_active_path(
    view: Pin<&mut PictureView>,
    spec: &ShapeSpec,
) -> bool {
    if !paths::path_editable_shape_layer(&view) {
        return false;
    }
    let Some((_, component)) = outlines(spec) else {
        return false;
    };
    let operation = PathOperation::from_option(spec.path_operation);
    edit_active(view, "Path Operation", |layer, width, height| {
        let Some(mut paths) = pictura_render::layer_shape_paths(layer, width, height) else {
            return false;
        };
        append_component(&mut paths, component, operation);
        pictura_render::set_layer_shape_paths(layer, &paths, width, height);
        pictura_render::set_layer_live_shape(layer, None);
        true
    })
}

pub(in crate::cxxqt_object::shapes) fn shape_add_path(
    mut view: Pin<&mut PictureView>,
    spec: &ShapeSpec,
) -> bool {
    let Some((kind, subpaths)) = outlines(spec) else {
        return false;
    };
    let operation = spec.path_operation;
    let paths = paths::path(&view);
    let exists = paths.as_ref().is_some_and(|path| !path.is_empty());
    if !exists && matches!(operation, 2 | 3) {
        return false;
    }
    if operation != 0 && paths::path_target_is_type(&view) {
        return false;
    }
    paths::begin_drawing(view.as_mut());
    let added = paths::edit(view.as_mut(), |path| {
        if operation != 0
            || path
                .subpaths
                .iter()
                .any(|sp| sp.operation != PathOperation::Shared)
        {
            append_component(
                &mut path.subpaths,
                subpaths,
                PathOperation::from_option(operation),
            );
            path.finish_editing();
        } else {
            for subpath in subpaths {
                path.add_subpath(subpath);
            }
        }
    })
    .is_some();
    if added {
        if operation == 0 {
            view.as_mut().edit(&label(kind), |_| Edit::Meta);
        } else {
            view.as_mut().edit("Path Operation", |_| Edit::Meta);
        }
    }
    added
}
