use super::*;

use crate::cxxqt_object::edit::{insertion_edit, Edit};
use crate::cxxqt_object::impl_layers_select::remap_links_after_insert;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};

pub(super) fn set_layers_panel_options(
    mut view: Pin<&mut PictureView>,
    add_copy: bool,
    use_default_masks: bool,
    add_mask_by_default: bool,
) {
    let mut rust = view.as_mut().rust_mut();
    rust.preferences.set_add_copy(add_copy);
    rust.preferences.set_use_default_masks(use_default_masks);
    rust.preferences
        .set_add_mask_by_default(add_mask_by_default);
}

pub(super) fn lock_group_layers_run(mut view: Pin<&mut PictureView>, group_path: &QString) -> i32 {
    let path = group_path.to_string();
    let mut changed = 0;
    view.as_mut().edit("Lock Group Layers", |rust| {
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        changed = pictura_render::lock_group_layers(doc, &path);
        if changed == 0 {
            Edit::None
        } else {
            Edit::Full
        }
    });
    changed as i32
}

pub(super) fn layers_can_delete(view: &PictureView, paths: &QStringList) -> bool {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return false;
    };
    let owned: Vec<String> = paths.iter().map(ToString::to_string).collect();
    let refs: Vec<&str> = owned.iter().map(String::as_str).collect();
    pictura_render::can_delete_paths(doc, &refs)
}

pub(super) fn layer_duplicate_to(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    target: &QString,
    mode: i32,
) -> bool {
    let path = path.to_string();
    let target = target.to_string();
    let edit = view.as_mut().edit("Duplicate Layer", |rust| {
        let add_copy = rust.preferences.add_copy();
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        let Some(created) = pictura_render::duplicate_path_to(doc, &path, &target, mode) else {
            return Edit::None;
        };
        if !add_copy {
            if let Some(layer) = pictura_render::resolve_path_mut(doc, &created) {
                if let Some(name) = layer.name.strip_suffix(" copy") {
                    layer.name = name.to_string();
                }
            }
        }
        let edit = insertion_edit(doc, &created);
        remap_links_after_insert(rust, &created);
        rust.select_only_layer(&created);
        edit
    });
    !matches!(edit, Edit::None)
}

pub(super) fn layer_can_duplicate_to(
    view: &PictureView,
    path: &QString,
    target: &QString,
    mode: i32,
) -> bool {
    view.rust().session.doc.as_ref().is_some_and(|doc| {
        pictura_render::can_duplicate_path_to(doc, &path.to_string(), &target.to_string(), mode)
    })
}
