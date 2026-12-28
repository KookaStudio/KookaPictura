use super::*;

use super::super::filter_tools::smart_apply;
use super::super::image_view::masks::positioned_coverage_thumbnail;
use crate::cxxqt_object::document_session::{FilterPreview, PreviewBaseline, PreviewSource};
use crate::cxxqt_object::edit::{structural, Edit};
use crate::cxxqt_object::geometry::layer_has_effects;
use crate::cxxqt_object::impl_core::Outcome;
use crate::cxxqt_object::state::PictureViewRust;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QList, QString, QStringList};
use pictura_core::{BlendMode, Document, PsdRect, SmartFilter, SmartObject};

/// The real layer path behind a synthetic smart-filter row path (`"0/@sf"` or
/// `"0/@sf/2"`), so a stray synthetic path never reaches the tree resolver.
pub(super) fn base_path(path: &str) -> &str {
    match path.find("/@sf") {
        Some(index) => &path[..index],
        None => path,
    }
}

pub(super) fn smart_object<'a>(doc: &'a Document, path: &str) -> Option<&'a SmartObject> {
    pictura_render::resolve_path(doc, base_path(path)).and_then(|layer| layer.smart_object())
}

pub(super) fn has_smart_filters(doc: &Document, path: &str) -> bool {
    smart_object(doc, path).is_some_and(|so| !so.smart_filters.is_empty())
}

pub(super) fn smart_filter_count(doc: &Document, path: &str) -> i32 {
    smart_object(doc, path).map_or(0, |so| so.smart_filters.len() as i32)
}

pub(super) fn smart_filter_name(doc: &Document, path: &str, i: i32) -> String {
    smart_object(doc, path)
        .and_then(|so| so.smart_filters.get(i as usize))
        .map(|filter| filter.name.clone())
        .unwrap_or_default()
}

pub(super) fn smart_filter_visible(doc: &Document, path: &str, i: i32) -> bool {
    smart_object(doc, path)
        .and_then(|so| so.smart_filters.get(i as usize))
        .is_some_and(|filter| filter.enabled)
}

fn mode_key(mode: BlendMode) -> String {
    String::from_utf8_lossy(&mode.to_psd_key()).into_owned()
}

fn parse_mode(key: &str) -> Option<BlendMode> {
    let bytes: [u8; 4] = key.as_bytes().try_into().ok()?;
    BlendMode::from_psd_key(bytes)
}

fn mode_allowed_doc(doc: &Document, mode: BlendMode) -> bool {
    mode != BlendMode::PassThrough
        && mode.allowed(
            pictura_render::document_color_mode(doc),
            pictura_render::document_bit_depth(doc),
        )
}

pub(super) fn smart_filter_blend_mode(doc: &Document, path: &str, i: i32) -> String {
    smart_object(doc, path)
        .and_then(|so| so.smart_filters.get(i as usize))
        .map_or_else(
            || mode_key(BlendMode::Normal),
            |filter| mode_key(filter.blend_mode),
        )
}

pub(super) fn smart_filter_opacity(doc: &Document, path: &str, i: i32) -> i32 {
    smart_object(doc, path)
        .and_then(|so| so.smart_filters.get(i as usize))
        .map_or(100, |filter| i32::from(filter.opacity))
}

pub(super) fn smart_filters_enabled(doc: &Document, path: &str) -> bool {
    smart_object(doc, path).is_some_and(|so| so.smart_filters_enabled)
}

pub(super) fn set_smart_filter_visible(
    doc: &mut Document,
    path: &str,
    i: i32,
    visible: bool,
) -> bool {
    let Some(layer) = pictura_render::resolve_path_mut(doc, base_path(path)) else {
        return false;
    };
    let Some(current) = layer
        .smart_object()
        .and_then(|so| so.smart_filters.get(i as usize))
        .map(|filter| filter.enabled)
    else {
        return false;
    };
    if current == visible {
        return false;
    }
    pictura_codec::set_smart_filter_enabled(layer, i as usize, visible).is_ok()
}

pub(super) fn set_smart_filters_enabled(doc: &mut Document, path: &str, enabled: bool) -> bool {
    let Some(layer) = pictura_render::resolve_path_mut(doc, base_path(path)) else {
        return false;
    };
    let Some(current) = layer.smart_object().map(|so| so.smart_filters_enabled) else {
        return false;
    };
    if current == enabled {
        return false;
    }
    pictura_codec::set_smart_filters_enabled(layer, enabled).is_ok()
}

pub(super) fn layer_has_smart_filters(view: &PictureView, layer_path: &QString) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| has_smart_filters(doc, &layer_path.to_string()))
}

pub(super) fn layer_smart_filter_count(view: &PictureView, layer_path: &QString) -> i32 {
    view.rust()
        .session
        .doc
        .as_ref()
        .map_or(0, |doc| smart_filter_count(doc, &layer_path.to_string()))
}

pub(super) fn layer_smart_filter_name(view: &PictureView, layer_path: &QString, i: i32) -> QString {
    let name = view
        .rust()
        .session
        .doc
        .as_ref()
        .map(|doc| smart_filter_name(doc, &layer_path.to_string(), i))
        .unwrap_or_default();
    QString::from(name.as_str())
}

pub(super) fn layer_smart_filter_visible(view: &PictureView, layer_path: &QString, i: i32) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| smart_filter_visible(doc, &layer_path.to_string(), i))
}

pub(super) fn layer_smart_filters_enabled(view: &PictureView, layer_path: &QString) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| smart_filters_enabled(doc, &layer_path.to_string()))
}

pub(super) fn layer_smart_filter_blend_mode(
    view: &PictureView,
    layer_path: &QString,
    i: i32,
) -> QString {
    let mode = view.rust().session.doc.as_ref().map_or_else(
        || mode_key(BlendMode::Normal),
        |doc| smart_filter_blend_mode(doc, &layer_path.to_string(), i),
    );
    QString::from(mode.as_str())
}

pub(super) fn layer_smart_filter_opacity(view: &PictureView, layer_path: &QString, i: i32) -> i32 {
    view.rust().session.doc.as_ref().map_or(100, |doc| {
        smart_filter_opacity(doc, &layer_path.to_string(), i)
    })
}

pub(super) fn smart_filter_blend_mode_allowed(view: &PictureView, key: &QString) -> bool {
    let Some(mode) = parse_mode(&key.to_string()) else {
        return false;
    };
    view.rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| mode_allowed_doc(doc, mode))
}

pub(super) fn preview_blending(
    rust: &mut PictureViewRust,
    path: &str,
    index: usize,
    opacity: u8,
    mode: BlendMode,
) -> Option<(PsdRect, bool)> {
    let path = base_path(path);
    {
        let doc = rust.session.doc.as_ref()?;
        if !mode_allowed_doc(doc, mode) {
            return None;
        }
        if let Some(preview) = rust.session.live.filter_preview() {
            if preview.layer_path != path {
                return None;
            }
        }
        let valid = pictura_render::resolve_path(doc, path)
            .and_then(|layer| layer.smart_object())
            .and_then(|so| so.smart_filters.get(index))
            .is_some();
        if !valid {
            return None;
        }
    }
    let existing = rust.session.live.take_filter_preview();
    let doc = rust.session.doc.as_mut()?;
    let layer = pictura_render::resolve_path_mut(doc, path)?;
    let baseline = match existing {
        Some(preview) => {
            preview.baseline.restore(layer);
            preview.baseline
        }
        None => PreviewBaseline::save(layer, None),
    };
    let rect = layer.rect;
    let opacity = opacity.min(100);
    pictura_codec::edit_layer(layer, |parts| {
        if let Some(filter) = parts
            .smart_object
            .as_mut()
            .and_then(|so| so.smart_filters.get_mut(index))
        {
            filter.blend_mode = mode;
            filter.opacity = opacity;
        }
    });
    let full = layer_has_effects(layer);
    rust.session.live.set_filter_preview(FilterPreview {
        layer_path: path.to_string(),
        baseline,
        rect,
        source: PreviewSource::Filter,
    });
    Some((rect, full))
}

pub(super) struct AppliedBlending {
    pub(super) changed: bool,
    pub(super) restored_preview: bool,
    pub(super) region: Option<PsdRect>,
    pub(super) full: bool,
}

pub(super) fn apply_blending(
    rust: &mut PictureViewRust,
    path: &str,
    index: usize,
    opacity: u8,
    mode: BlendMode,
) -> Option<AppliedBlending> {
    let path = base_path(path);
    let opacity = opacity.min(100);
    {
        let doc = rust.session.doc.as_ref()?;
        if !mode_allowed_doc(doc, mode) {
            return None;
        }
        if let Some(preview) = rust.session.live.filter_preview() {
            if preview.layer_path != path {
                return None;
            }
        }
        let valid = pictura_render::resolve_path(doc, path)
            .and_then(|layer| layer.smart_object())
            .and_then(|so| so.smart_filters.get(index))
            .is_some();
        if !valid {
            return None;
        }
    }
    let existing = rust.session.live.take_filter_preview();
    let restored_preview = existing.is_some();
    let doc = rust.session.doc.as_mut()?;
    let layer = pictura_render::resolve_path_mut(doc, path)?;
    if let Some(preview) = existing {
        preview.baseline.restore(layer);
    }
    let current = layer.smart_object()?.smart_filters.get(index)?.clone();
    if current.blend_mode == mode && current.opacity == opacity {
        return Some(AppliedBlending {
            changed: false,
            restored_preview,
            region: None,
            full: false,
        });
    }
    if pictura_codec::set_smart_filter_blending(layer, index, mode, opacity).is_err() {
        return None;
    }
    let full = layer_has_effects(layer);
    let region = pictura_render::damage::influence(doc, path);
    Some(AppliedBlending {
        changed: true,
        restored_preview,
        region,
        full,
    })
}

/// Filter `i` on `layer_path`, when there is one.
pub(super) fn stored_filter<'a>(
    view: &'a PictureView,
    layer_path: &QString,
    i: i32,
) -> Option<&'a SmartFilter> {
    let path = layer_path.to_string();
    view.rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| smart_object(doc, &path))
        .and_then(|so| so.smart_filters.get(usize::try_from(i).ok()?))
}

pub(super) fn layer_smart_filter_edit_kind(
    view: &PictureView,
    layer_path: &QString,
    i: i32,
) -> i32 {
    stored_filter(view, layer_path, i).map_or(0, smart_apply::edit_kind)
}

pub(super) fn layer_smart_filter_kinds(
    view: &PictureView,
    layer_path: &QString,
    i: i32,
) -> QStringList {
    let mut list = QStringList::default();
    if let Some((steps, _)) = stored_filter(view, layer_path, i).and_then(smart_apply::record_steps)
    {
        for step in steps {
            list.append(QString::from(step.kind.as_str()));
        }
    }
    list
}

pub(super) fn layer_smart_filter_params(
    view: &PictureView,
    layer_path: &QString,
    i: i32,
) -> QList<f64> {
    let Some((steps, _)) = stored_filter(view, layer_path, i).and_then(smart_apply::record_steps)
    else {
        return QList::default();
    };
    let mut out = QList::default();
    for step in steps {
        let mut slots = step.slots;
        // A stored Adaptive Wide Angle step carries its constraints: keep
        // them for the re-edit and name them by id, as the dialog's slots do.
        if step.kind == "adaptive-wide-angle" {
            match (
                pictura_filters::FilterKind::AdaptiveWideAngle
                    .spec()
                    .value_mut(&mut slots, "constraints_id"),
                crate::cxxqt_object::filter_tools::adaptive_wide_angle::awa_register_records(
                    &step.resources,
                ),
            ) {
                (Some(id), Some(kept)) => *id = f64::from(kept),
                _ => return QList::default(),
            }
        }
        for v in slots {
            out.append(v);
        }
    }
    out
}

pub(super) fn smart_filter_edit_begin(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
    i: i32,
) -> bool {
    let Ok(index) = usize::try_from(i) else {
        return false;
    };
    let path = base_path(&layer_path.to_string()).to_string();
    smart_apply::edit_begin(&mut view.as_mut().rust_mut(), &path, index)
}

pub(super) fn smart_filter_edit_end(mut view: Pin<&mut PictureView>) {
    smart_apply::edit_end(&mut view.as_mut().rust_mut());
}

pub(super) fn set_layer_smart_filter_visible(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
    i: i32,
    visible: bool,
) -> bool {
    let path = layer_path.to_string();
    let changed = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => set_smart_filter_visible(doc, &path, i, visible),
        None => false,
    };
    if changed {
        let region = view
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::damage::influence(doc, base_path(&path)));
        view.as_mut()
            .edit("Smart Filter Visibility", |_| match region {
                Some(rect) => Edit::regions(vec![rect], true),
                None => Edit::Full,
            });
    }
    changed
}

pub(super) fn set_layer_smart_filters_enabled(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
    enabled: bool,
) -> bool {
    let path = layer_path.to_string();
    let changed = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => set_smart_filters_enabled(doc, &path, enabled),
        None => false,
    };
    if changed {
        let region = view
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::damage::influence(doc, base_path(&path)));
        view.as_mut()
            .edit("Smart Filter Visibility", |_| match region {
                Some(rect) => Edit::regions(vec![rect], true),
                None => Edit::Full,
            });
    }
    changed
}

pub(super) fn convert_for_smart_filters(mut view: Pin<&mut PictureView>, path: &QString) -> bool {
    let path = path.to_string();
    let before = view
        .rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| pictura_render::damage::influence(doc, base_path(&path)));
    let changed = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => pictura_render::convert_for_smart_filters(doc, &path),
        None => false,
    };
    if changed {
        let after = view
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::damage::influence(doc, base_path(&path)));
        view.as_mut()
            .edit("Convert for Smart Filters", |_| structural(before, after));
    }
    changed
}

pub(super) fn delete_layer_smart_filter(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
    i: i32,
) -> bool {
    let path = layer_path.to_string();
    let changed = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => pictura_render::delete_smart_filter(doc, base_path(&path), i.max(0) as usize),
        None => false,
    };
    if changed {
        let region = view
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::damage::influence(doc, base_path(&path)));
        view.as_mut().edit("Delete Smart Filter", |_| match region {
            Some(rect) => Edit::regions(vec![rect], true),
            None => Edit::Full,
        });
    }
    changed
}

pub(super) fn clear_layer_smart_filters(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
) -> bool {
    let path = layer_path.to_string();
    let changed = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => pictura_render::clear_smart_filters(doc, base_path(&path)),
        None => false,
    };
    if changed {
        let region = view
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::damage::influence(doc, base_path(&path)));
        view.as_mut().edit("Clear Smart Filters", |_| match region {
            Some(rect) => Edit::regions(vec![rect], true),
            None => Edit::Full,
        });
    }
    changed
}

pub(super) fn layer_smart_filter_develops_raw(
    view: &PictureView,
    layer_path: &QString,
    i: i32,
) -> bool {
    let path = layer_path.to_string();
    let filters = view
        .rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| smart_object(doc, &path))
        .map_or(&[][..], |so| so.smart_filters.as_slice());
    match usize::try_from(i) {
        Ok(index) => filters
            .get(index)
            .is_some_and(pictura_codec::is_raw_develop_filter),
        Err(_) => filters.iter().any(pictura_codec::is_raw_develop_filter),
    }
}

pub(super) fn start_smart_filter_removal(
    view: Pin<&mut PictureView>,
    layer_path: &QString,
    i: i32,
) -> bool {
    let rust = view.rust();
    if rust.session.read_only() || rust.modal_transform_blocks_edit() {
        return false;
    }
    let path = base_path(&layer_path.to_string()).to_string();
    let landed_path = path.clone();
    let index = usize::try_from(i).ok();
    let label = match index {
        Some(_) => "Delete Smart Filter",
        None => "Clear Smart Filters",
    };
    view.start_job(
        label,
        move |doc| {
            let before = pictura_render::damage::influence(doc, &path);
            let removed = match index {
                Some(index) => pictura_render::delete_smart_filter(doc, &path, index),
                None => pictura_render::clear_smart_filters(doc, &path),
            };
            removed.then_some(Outcome {
                rect: before,
                ..Outcome::default()
            })
        },
        move |rust, outcome| {
            let after = rust
                .session
                .doc
                .as_ref()
                .and_then(|doc| pictura_render::damage::influence(doc, &landed_path));
            structural(outcome.rect, after)
        },
    )
}

pub(super) fn layer_has_smart_filter_mask(view: &PictureView, layer_path: &QString) -> bool {
    view.rust().session.doc.as_ref().is_some_and(|doc| {
        pictura_render::has_smart_filter_mask(doc, base_path(&layer_path.to_string()))
    })
}

pub(super) fn layer_smart_filter_mask_disabled(view: &PictureView, layer_path: &QString) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| smart_object(doc, &layer_path.to_string()))
        .is_some_and(|object| object.filter_mask.is_some() && !object.filter_mask_enabled)
}

pub(super) fn set_layer_smart_filter_mask_enabled(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
    enabled: bool,
) -> bool {
    let path = layer_path.to_string();
    let path = base_path(&path);
    let mut rust = view.as_mut().rust_mut();
    let Some(doc) = rust.session.doc.as_mut() else {
        return false;
    };
    let Some(layer) = pictura_render::resolve_path_mut(doc, path) else {
        return false;
    };
    if layer
        .smart_object()
        .is_none_or(|object| object.filter_mask.is_none() || object.filter_mask_enabled == enabled)
        || pictura_codec::set_filter_mask_enabled(layer, enabled).is_err()
    {
        return false;
    }
    let region = pictura_render::damage::influence(doc, path);
    view.as_mut()
        .edit("Filter Mask Visibility", |_| match region {
            Some(rect) => Edit::regions(vec![rect], true),
            None => Edit::Full,
        });
    true
}

pub(super) fn layer_smart_filter_mask_thumbnail(
    view: &PictureView,
    layer_path: &QString,
    size: i32,
) -> QImage {
    let image = (|| {
        let doc = view.rust().session.doc.as_ref()?;
        let object = smart_object(doc, &layer_path.to_string())?;
        let mask = object.filter_mask.as_ref()?;
        positioned_coverage_thumbnail(
            mask.rect,
            Some(&mask.data),
            if object.filter_mask_extend_with_white {
                255
            } else {
                0
            },
            doc.width,
            doc.height,
            size.clamp(0, 64) as u32,
        )
    })();
    image.unwrap_or_default()
}

pub(super) fn add_layer_smart_filter_mask(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
) -> bool {
    let path = layer_path.to_string();
    let path = base_path(&path);
    let mut rust = view.as_mut().rust_mut();
    let selection = smart_apply::selection_mask(&rust);
    let Some(doc) = rust.session.doc.as_mut() else {
        return false;
    };
    if !pictura_render::add_smart_filter_mask(doc, path, selection) {
        return false;
    }
    let region = pictura_render::damage::influence(doc, path);
    view.as_mut().edit("Add Filter Mask", |_| match region {
        Some(rect) => Edit::regions(vec![rect], true),
        None => Edit::Full,
    });
    true
}

pub(super) fn delete_layer_smart_filter_mask(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
) -> bool {
    let path = layer_path.to_string();
    let changed = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => pictura_render::delete_smart_filter_mask(doc, base_path(&path)),
        None => false,
    };
    if changed {
        let region = view
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::damage::influence(doc, base_path(&path)));
        view.as_mut().edit("Delete Filter Mask", |_| match region {
            Some(rect) => Edit::regions(vec![rect], true),
            None => Edit::Full,
        });
    }
    changed
}

pub(super) fn reorder_layer_smart_filter(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
    from: i32,
    to: i32,
) -> bool {
    if from == to || from < 0 || to < 0 {
        return false;
    }
    let path = layer_path.to_string();
    let changed = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => {
            pictura_render::reorder_smart_filters(doc, base_path(&path), from as usize, to as usize)
        }
        None => false,
    };
    if changed {
        let region = view
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::damage::influence(doc, base_path(&path)));
        view.as_mut()
            .edit("Reorder Smart Filters", |_| match region {
                Some(rect) => Edit::regions(vec![rect], true),
                None => Edit::Full,
            });
    }
    changed
}

pub(super) fn smart_filter_blend_preview(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
    i: i32,
    opacity: i32,
    mode: &QString,
) -> bool {
    let Some(mode) = parse_mode(&mode.to_string()) else {
        return false;
    };
    let Ok(index) = usize::try_from(i) else {
        return false;
    };
    let opacity = opacity.clamp(0, 100) as u8;
    let path = layer_path.to_string();
    let region = {
        let mut rust = view.as_mut().rust_mut();
        preview_blending(&mut rust, &path, index, opacity, mode)
    };
    let Some((rect, full)) = region else {
        return false;
    };
    view.preview(|_| {
        if full {
            Edit::Full
        } else {
            Edit::regions(vec![rect], false)
        }
    });
    true
}

pub(super) fn smart_filter_blend_apply(
    mut view: Pin<&mut PictureView>,
    layer_path: &QString,
    i: i32,
    opacity: i32,
    mode: &QString,
) -> bool {
    let Some(mode) = parse_mode(&mode.to_string()) else {
        return false;
    };
    let Ok(index) = usize::try_from(i) else {
        return false;
    };
    let opacity = opacity.clamp(0, 100) as u8;
    let path = layer_path.to_string();
    let outcome = {
        let mut rust = view.as_mut().rust_mut();
        apply_blending(&mut rust, &path, index, opacity, mode)
    };
    let Some(outcome) = outcome else {
        return false;
    };
    if outcome.changed {
        let edit = if outcome.full {
            Edit::Full
        } else {
            match outcome.region {
                Some(rect) => Edit::regions(vec![rect], true),
                None => Edit::Full,
            }
        };
        view.as_mut()
            .edit("Smart Filter Blending Options", |_| edit);
    } else if outcome.restored_preview {
        view.preview(|_| Edit::Full);
    }
    true
}

pub(super) fn smart_filter_blend_cancel(mut view: Pin<&mut PictureView>) -> bool {
    let restored = {
        let mut rust = view.as_mut().rust_mut();
        crate::cxxqt_object::impl_filters::cancel_filter_preview(&mut rust)
    };
    let Some(rect) = restored else {
        return false;
    };
    view.preview(|_| match rect {
        Some(rect) => Edit::regions(vec![rect], false),
        None => Edit::Full,
    });
    true
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cxxqt_object::document_session::DocumentSession;
    use crate::history::{History, Snapshot};
    use crate::layer_target::LayerTarget;
    use pictura_core::{BitDepth, ColorMode};
    use pictura_render::apply_smart_filter_chain;

    fn camera_raw_exposure_doc() -> Document {
        let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        doc.layers =
            pictura_core::LayerStack::from_layers(vec![super::super::super::tests::pixel_layer(
                "Layer",
                4,
                4,
                (40, 80, 120),
            )]);
        assert!(pictura_render::convert_to_smart_object(&mut doc, "0"));
        let layer = pictura_render::resolve_path_mut(&mut doc, "0").expect("layer");
        let settings = pictura_core::PicturaRawSettings {
            basic: pictura_core::CrsSettings {
                exposure: Some(1.0),
                ..Default::default()
            },
            ..Default::default()
        };
        pictura_codec::attach_pictura_raw_filter(layer, &settings, None).expect("attach filter");
        doc
    }

    /// A round-tripped document, so the smart filter lives in a preserved `SoLd`
    /// block (the save source of truth), as it does for an imported PSD.
    fn preserved_smart_filter_doc() -> Document {
        let bytes = pictura_codec::write_psd(&camera_raw_exposure_doc()).expect("writes");
        pictura_codec::read_psd(&bytes).expect("re-reads with a preserved SoLd")
    }

    #[test]
    fn row_api_round_trips_filter_and_group_flags() {
        let mut doc = camera_raw_exposure_doc();
        assert!(has_smart_filters(&doc, "0"));
        assert_eq!(smart_filter_count(&doc, "0"), 1);
        assert_eq!(
            smart_filter_name(&doc, "0", 0),
            pictura_codec::CAMERA_RAW_FILTER_NAME
        );
        assert!(smart_filter_visible(&doc, "0", 0));
        assert!(smart_filters_enabled(&doc, "0"));
        assert_eq!(smart_filter_blend_mode(&doc, "0", 0), "norm");
        assert_eq!(smart_filter_opacity(&doc, "0", 0), 100);

        assert!(set_smart_filter_visible(&mut doc, "0", 0, false));
        assert!(!smart_filter_visible(&doc, "0", 0));
        assert!(!set_smart_filter_visible(&mut doc, "0", 0, false));

        assert!(set_smart_filters_enabled(&mut doc, "0", false));
        assert!(!smart_filters_enabled(&doc, "0"));
        assert!(!set_smart_filters_enabled(&mut doc, "0", false));

        // Synthetic row paths resolve to the same layer.
        assert_eq!(smart_filter_count(&doc, "0/@sf"), 1);
        assert!(has_smart_filters(&doc, "0/@sf/0"));
    }

    #[test]
    fn disabled_group_bypasses_the_chain() {
        let doc = camera_raw_exposure_doc();
        let so = pictura_render::resolve_path(&doc, "0")
            .and_then(|layer| layer.smart_object())
            .expect("smart object");
        let base = pictura_core::PixelBuffer {
            width: 4,
            height: 4,
            channels: 4,
            data: vec![30u8; 4 * 4 * 4].into(),
        };
        let filter = so.smart_filters.first().expect("filter");
        let disabled = apply_smart_filter_chain(&base, std::slice::from_ref(filter), false);
        assert_eq!(disabled.data.as_ref(), base.data.as_ref());

        let enabled = apply_smart_filter_chain(&base, std::slice::from_ref(filter), true);
        assert_ne!(enabled.data.as_ref(), base.data.as_ref());
    }

    #[test]
    fn toggles_persist_on_a_preserved_smart_object() {
        let mut doc = preserved_smart_filter_doc();
        let layer = pictura_render::resolve_path(&doc, "0").expect("layer");
        assert!(
            layer.extra_blocks().iter().any(|b| &b.key == b"SoLd"),
            "the round trip leaves a preserved SoLd"
        );

        assert!(set_smart_filter_visible(&mut doc, "0", 0, false));
        assert!(set_smart_filters_enabled(&mut doc, "0", false));

        let bytes = pictura_codec::write_psd(&doc).expect("writes");
        let back = pictura_codec::read_psd(&bytes).expect("re-reads");
        let so = pictura_render::resolve_path(&back, "0")
            .and_then(|layer| layer.smart_object())
            .expect("smart object survives");
        assert!(!so.smart_filters[0].enabled, "filter toggle persists");
        assert!(!so.smart_filters_enabled, "group toggle persists");
    }

    #[test]
    fn app_setter_changes_the_composite_and_records_one_state() {
        let mut doc = preserved_smart_filter_doc();
        let before = pictura_render::composite_rgba(&doc);
        let mut history = History::default();

        // Replays the `set_layer_smart_filter_visible` bridge body: the real
        // `PictureView` is a C++-constructed QObject with no Rust constructor
        // (see `tests_impl::move_profile`), so the pure setter plus the bridge's
        // one capture stand in for the ffi row.
        assert!(set_smart_filter_visible(&mut doc, "0", 0, false));
        let after = pictura_render::composite_rgba(&doc);
        assert_ne!(
            before.data, after.data,
            "disabling the filter changes the composite"
        );
        history.capture(
            Snapshot {
                quick_mask: None,
                doc: doc.clone(),
                selection: None,
            },
            "Smart Filter Visibility",
        );
        assert_eq!(history.count(), 1, "exactly one history state");
        assert_eq!(history.label(0), "Smart Filter Visibility");
    }

    #[test]
    fn add_reorder_delete_and_clear_reach_the_preserved_descriptor() {
        let ids = |doc: &Document| {
            pictura_render::resolve_path(doc, "0")
                .and_then(|layer| layer.smart_object())
                .map(|so| {
                    so.smart_filters
                        .iter()
                        .map(|f| f.filter_id)
                        .collect::<Vec<_>>()
                })
                .unwrap_or_default()
        };
        let mut doc = preserved_smart_filter_doc();
        assert!(pictura_render::add_smart_filter(
            &mut doc,
            "0",
            4242,
            "Second",
            &[]
        ));
        assert_eq!(ids(&doc), vec![2683, 4242]);

        assert!(pictura_render::reorder_smart_filters(&mut doc, "0", 0, 1));
        assert_eq!(ids(&doc), vec![4242, 2683]);

        assert!(pictura_render::delete_smart_filter(&mut doc, "0", 0));
        assert_eq!(ids(&doc), vec![2683]);
        let back = pictura_codec::read_psd(&pictura_codec::write_psd(&doc).expect("writes"))
            .expect("re-reads");
        assert_eq!(
            ids(&back),
            vec![2683],
            "the edit survives a write and re-read"
        );

        assert!(pictura_render::clear_smart_filters(&mut doc, "0"));
        assert!(ids(&doc).is_empty());
    }

    fn rust_with_doc(doc: Document) -> PictureViewRust {
        PictureViewRust {
            session: DocumentSession::with_document(doc),
            layer_target: LayerTarget::only("0"),
            ..Default::default()
        }
    }

    #[test]
    fn blending_mode_gating_follows_document() {
        let lab = Document::new(4, 4, ColorMode::Lab, BitDepth::Eight);
        for mode in [
            BlendMode::ColorDodge,
            BlendMode::ColorBurn,
            BlendMode::Lighten,
            BlendMode::Darken,
            BlendMode::Difference,
            BlendMode::Exclusion,
            BlendMode::Subtract,
            BlendMode::Divide,
        ] {
            assert!(!mode_allowed_doc(&lab, mode), "{mode:?}");
        }
        assert!(mode_allowed_doc(&lab, BlendMode::Normal));
        assert!(mode_allowed_doc(&lab, BlendMode::Multiply));

        let mut hdr = Document::new(4, 4, ColorMode::Rgb, BitDepth::ThirtyTwo);
        hdr.source
            .set_native(
                Some(BitDepth::ThirtyTwo),
                Some(pictura_core::SourcePlanes {
                    depth: BitDepth::ThirtyTwo,
                    width: 4,
                    height: 4,
                    samples: pictura_core::Samples::F32(vec![0.0; 4 * 4 * 4].into()),
                }),
            )
            .expect("valid source planes");
        assert!(!mode_allowed_doc(&hdr, BlendMode::Overlay));
        assert!(!mode_allowed_doc(&hdr, BlendMode::ColorBurn));
        assert!(!mode_allowed_doc(&hdr, BlendMode::Screen));
        assert!(mode_allowed_doc(&hdr, BlendMode::Multiply));
        assert!(!mode_allowed_doc(&hdr, BlendMode::PassThrough));
    }

    #[test]
    fn preview_and_cancel_restore_blending() {
        let doc = preserved_smart_filter_doc();
        let base = pictura_render::composite_rgba(&doc);
        let mut rust = rust_with_doc(doc);
        let (rect, _) =
            preview_blending(&mut rust, "0", 0, 25, BlendMode::Multiply).expect("preview");
        assert_eq!(rect.width(), 4);
        assert!(rust.session.live.filter_preview().is_some());
        let previewed = pictura_render::composite_rgba(rust.session.doc.as_ref().unwrap());
        assert_ne!(previewed.data, base.data);
        assert_eq!(
            smart_filter_blend_mode(rust.session.doc.as_ref().unwrap(), "0", 0),
            "mul "
        );
        assert_eq!(
            smart_filter_opacity(rust.session.doc.as_ref().unwrap(), "0", 0),
            25
        );
        let restored =
            crate::cxxqt_object::impl_filters::cancel_filter_preview(&mut rust).expect("cancel");
        assert!(restored.is_some(), "a preview was open");
        assert!(rust.session.live.filter_preview().is_none());
        let after = pictura_render::composite_rgba(rust.session.doc.as_ref().unwrap());
        assert_eq!(after.data, base.data);
        assert_eq!(
            smart_filter_blend_mode(rust.session.doc.as_ref().unwrap(), "0", 0),
            "norm"
        );
        assert_eq!(
            smart_filter_opacity(rust.session.doc.as_ref().unwrap(), "0", 0),
            100
        );
    }

    #[test]
    fn apply_blending_updates_chain_and_preserved_descriptor() {
        let doc = preserved_smart_filter_doc();
        let before_config = doc
            .layers
            .first()
            .and_then(|layer| layer.smart_object())
            .expect("smart object")
            .config_descriptor
            .clone();
        let base = pictura_render::composite_rgba(&doc);
        let mut rust = rust_with_doc(doc);
        preview_blending(&mut rust, "0", 0, 25, BlendMode::Multiply).expect("preview");
        let outcome = apply_blending(&mut rust, "0", 0, 40, BlendMode::Multiply).expect("apply");
        assert!(outcome.changed);
        assert!(outcome.restored_preview);
        assert!(rust.session.live.filter_preview().is_none());
        let doc = rust.session.doc.as_ref().unwrap();
        let so = pictura_render::resolve_path(doc, "0")
            .and_then(|layer| layer.smart_object())
            .expect("smart object");
        assert_eq!(so.smart_filters[0].blend_mode, BlendMode::Multiply);
        assert_eq!(so.smart_filters[0].opacity, 40);
        assert_ne!(
            so.config_descriptor.as_slice(),
            before_config.as_slice(),
            "the preserved descriptor is rewritten"
        );
        assert_ne!(pictura_render::composite_rgba(doc).data, base.data);

        let outcome = apply_blending(&mut rust, "0", 0, 40, BlendMode::Multiply).expect("no-op");
        assert!(!outcome.changed);
        assert!(!outcome.restored_preview);
        preview_blending(&mut rust, "0", 0, 40, BlendMode::Multiply).expect("preview same");
        let outcome = apply_blending(&mut rust, "0", 0, 40, BlendMode::Multiply).expect("no-op");
        assert!(!outcome.changed);
        assert!(outcome.restored_preview);
    }
}
