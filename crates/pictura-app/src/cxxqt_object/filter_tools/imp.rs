use super::*;

use super::super::filter_map::filter_from_kind_params;
use super::super::helpers::{active_layer_visible, active_pixel_layer};
use super::super::helpers_composite::{
    buffer_to_image, buffer_to_rgba_bytes, layer_buffer, level_display_image,
    premultiplied_display_image,
};
use super::super::impl_filters::{
    apply_filter_active, apply_filter_active_region, apply_op_active_region, cancel_filter_preview,
    ActiveOp,
};
use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QByteArray, QImage, QList, QString, QStringList};
use pictura_core::{layer_pixel_locked, BitDepth, Document, Layer, PixelBuffer, PsdRect};

pub(super) fn apply_filter_params(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
) -> bool {
    let kind_s = kind.to_string();
    if !super::super::filter_map::is_filter_command(&kind_s) {
        return false;
    }
    if let Some(reason) = depth_refusal(&kind_s, view.rust().session.doc.as_ref())
        .or_else(|| native_target_refusal(view.rust()))
    {
        eprintln!("pictura: filter '{kind_s}' refused: {reason}");
        view.as_mut().rust_mut().filter_error = Some(reason);
        return false;
    }
    let params_v: Vec<f64> = params.into_iter().copied().collect();
    if !filter_params_allowed(&kind_s, &params_v, view.rust().session.doc.as_ref()) {
        return false;
    }
    // On a Smart Object the filter becomes a Smart Filter.
    if let Some(applied) = smart_apply::route_commit(view.as_mut(), &kind_s, &params_v, "Filter") {
        return applied;
    }
    let params_v = super::super::filter_map::commit_params(&kind_s, &params_v);
    let params_v = lens_blur_depths::commit_slots(&kind_s, view.rust(), &params_v);
    let fade_capture = crate::cxxqt_object::fade::capture(view.rust());
    let region = {
        let mut rust = view.as_mut().rust_mut();
        apply_filter_active(&mut rust, &kind_s, &params_v, true)
    };
    let Some(region) = region else {
        let reason = view.rust().filter_error.clone().unwrap_or_default();
        eprintln!("pictura: filter '{kind_s}' refused: {reason}");
        return false;
    };
    let outcome = if view.rust().session.quick_mask.active {
        Edit::Meta
    } else {
        match region {
            Some(rect) => Edit::regions(vec![rect], false),
            None => Edit::Full,
        }
    };
    view.as_mut().edit("Filter", |rust| {
        rust.session.history_log_detail = crate::history_log::filter_detail(&kind_s, &params_v);
        outcome
    });
    if let Some(capture) = fade_capture {
        let label = super::super::filter_map::descriptor::descriptor(&kind_s)
            .map_or_else(|| kind_s.clone(), |spec| spec.label.to_string());
        crate::cxxqt_object::fade::record(&mut view.as_mut().rust_mut(), capture, &label);
    }
    true
}

pub(super) fn filter_preview(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
) -> bool {
    let kind_s = kind.to_string();
    if !super::super::filter_map::is_filter_command(&kind_s)
        || depth_refusal(&kind_s, view.rust().session.doc.as_ref()).is_some()
        || native_target_refusal(view.rust()).is_some()
    {
        return false;
    }
    let params_v: Vec<f64> = params.into_iter().copied().collect();
    if !filter_params_allowed(&kind_s, &params_v, view.rust().session.doc.as_ref()) {
        return false;
    }
    let region = {
        let mut rust = view.as_mut().rust_mut();
        apply_filter_active(&mut rust, &kind_s, &params_v, false)
    };
    let Some(region) = region else {
        {
            let mut rust = view.as_mut().rust_mut();
            let _ = cancel_filter_preview(&mut rust);
        }
        view.as_mut().recomposite();
        return false;
    };
    match region {
        Some(rect) => view.as_mut().refresh_region(rect),
        None => view.as_mut().recomposite(),
    }
    true
}

/// Filters that resolve pixel position or a global statistic against the whole
/// layer, so a cropped section preview would not match the commit: De-Interlace
/// keys its field on the absolute row index, Diffuse hashes the pixel's
/// absolute coordinates, Lighting resolves its light span
/// against the crop, Lens Flare places and sizes itself as a fraction of the
/// buffer, Shear shifts each row by
/// a fraction of the buffer's half-width, Displace stretches or tiles its
/// map from the buffer's corner, Lens Blur's depth map and Liquify's mesh
/// align to the layer's rectangle, Picture Frame sizes and insets itself as a
/// fraction of the buffer, Radial Blur normalizes its centre to the buffer,
/// Clouds, Difference Clouds and Fibers generate a field from the buffer
/// dimensions, and the Blur Gallery (Field Blur, Iris Blur, Tilt-Shift, Path
/// Blur, and Spin Blur) places its pins, paths, and spins as fractions of the
/// buffer.
pub(crate) fn filter_preview_needs_whole_layer(kind: &str) -> bool {
    super::super::filter_map::descriptor::descriptor(kind)
        .is_some_and(|descriptor| descriptor.whole_layer)
}

pub(super) fn filter_preview_section(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
) -> bool {
    let kind_s = kind.to_string();
    if depth_refusal(&kind_s, view.rust().session.doc.as_ref()).is_some()
        || native_target_refusal(view.rust()).is_some()
    {
        return false;
    }
    let params_v: Vec<f64> = params.into_iter().copied().collect();
    if !filter_params_allowed(&kind_s, &params_v, view.rust().session.doc.as_ref()) {
        return false;
    }
    let visible = pictura_core::PsdRect {
        top: y,
        left: x,
        bottom: y + h.max(0),
        right: x + w.max(0),
    };
    let section = (!filter_preview_needs_whole_layer(&kind_s)).then_some(visible);
    let region = {
        let mut rust = view.as_mut().rust_mut();
        apply_filter_active_region(&mut rust, &kind_s, &params_v, false, section)
    };
    let Some(region) = region else {
        {
            let mut rust = view.as_mut().rust_mut();
            let _ = cancel_filter_preview(&mut rust);
        }
        view.as_mut().recomposite();
        return false;
    };
    match region {
        Some(rect) => view.as_mut().refresh_region(rect),
        None => view.as_mut().recomposite(),
    }
    true
}

pub(super) fn filter_preview_cancel(mut view: Pin<&mut PictureView>) -> bool {
    let region = {
        let mut rust = view.as_mut().rust_mut();
        cancel_filter_preview(&mut rust)
    };
    let Some(region) = region else {
        return false;
    };
    match region {
        Some(rect) => view.as_mut().refresh_region(rect),
        None => view.as_mut().recomposite(),
    }
    true
}

pub(super) fn filter_has_last(view: Pin<&mut PictureView>) -> bool {
    view.rust().last_filter.is_some()
}

pub(super) fn filter_last_kind(view: Pin<&mut PictureView>) -> QString {
    view.rust()
        .last_filter
        .as_ref()
        .map(|(kind, _)| QString::from(kind.as_str()))
        .unwrap_or_default()
}

pub(super) fn filter_last_params(view: Pin<&mut PictureView>) -> QList<f64> {
    view.rust()
        .last_filter
        .as_ref()
        .map(|(_, params)| params.iter().copied().collect())
        .unwrap_or_default()
}

pub(super) fn filter_target_ready(view: Pin<&mut PictureView>) -> bool {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    // A mask target routes filters and adjustments to coverage instead of the
    // layer, so a fill/adjustment/group layer is a valid target while its mask
    // is active.
    if crate::cxxqt_object::helpers::mask_editing(rust) {
        return true;
    }
    let active = rust.layer_target.single();
    active_layer_visible(doc, active)
        && active_pixel_layer(doc, active).is_some_and(|layer| !layer_pixel_locked(layer))
}

pub(super) fn filter_target_smart(view: &PictureView) -> bool {
    smart_apply::on_smart_object(view.rust())
}

pub(super) fn filter_target_empty(view: Pin<&mut PictureView>) -> bool {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    active_pixel_layer(doc, rust.layer_target.single())
        .is_some_and(|layer| selected_area_empty(layer, rust.session.selection.as_ref()))
}

/// Whether `layer` has no non-transparent pixel inside `selection` (the
/// whole layer when there is none). Layer masks do not count: a filter still
/// writes the pixels a mask hides.
pub(super) fn selected_area_empty(
    layer: &Layer,
    selection: Option<&pictura_select::Selection>,
) -> bool {
    let r = layer.rect;
    let (w, h) = (r.width().max(0) as usize, r.height().max(0) as usize);
    if w == 0 || h == 0 || !layer.channels().iter().any(|c| c.id == 0) {
        return true;
    }
    let alpha = layer.channels().iter().find(|c| c.id == -1);
    let opaque = |x: usize, y: usize| alpha.is_none_or(|a| a.data.get(y * w + x) != Some(&0));
    let selected = |x: usize, y: usize| {
        selection.is_none_or(|s| {
            let (dx, dy) = (r.left + x as i32, r.top + y as i32);
            dx >= 0
                && dy >= 0
                && (dx as u32) < s.width
                && (dy as u32) < s.height
                && s.data
                    .sample(dy as usize * s.width as usize + dx as usize)
                    .is_some_and(|v| v > 0)
        })
    };
    !(0..h).any(|y| (0..w).any(|x| opaque(x, y) && selected(x, y)))
}

pub(super) fn filter_kind_supported(kind: &QString) -> bool {
    super::super::filter_map::is_filter_command(&kind.to_string())
}

pub(super) fn filter_descriptors() -> Vec<ffi::FilterDescriptorRow> {
    super::super::filter_map::descriptor::all()
        .map(|descriptor| {
            let params = descriptor
                .params
                .iter()
                .map(|param| {
                    let mut choices = QStringList::default();
                    for choice in param.choices {
                        choices.append(QString::from(*choice));
                    }
                    let mut initial = QList::<f64>::default();
                    for value in param.initial {
                        initial.append(*value);
                    }
                    ffi::FilterParamRow {
                        control: param.control as i32,
                        label: QString::from(param.label),
                        minimum: param.minimum,
                        maximum: param.maximum,
                        value: param.value,
                        slot_count: param.slots() as i32,
                        decimals: param.decimals,
                        suffix: QString::from(param.suffix),
                        choices,
                        initial,
                        measures_pixels: param.pixel_distance,
                    }
                })
                .collect();
            let mut path = QStringList::default();
            for part in descriptor.path {
                path.append(QString::from(*part));
            }
            ffi::FilterDescriptorRow {
                kind: QString::from(descriptor.id),
                path,
                menu: descriptor.menu,
                label: QString::from(descriptor.label),
                params,
                whole_layer: descriptor.whole_layer,
                dialog: descriptor.dialog as i32,
                map_after_ok: descriptor.map_after_ok,
                preview_pane: descriptor.preview_pane,
                stacked: descriptor.stacked,
                preview_below: descriptor.preview_below,
                live_preview: descriptor.live_preview,
                gallery_rank: descriptor.gallery.map_or(-1, i32::from),
            }
        })
        .collect()
}

pub(super) fn filter_param_arity(kind: &QString) -> i32 {
    super::super::filter_map::filter_param_arity(&kind.to_string())
        .map(|n| n as i32)
        .unwrap_or(-1)
}

pub(super) fn filter_param_warning(kind: &QString, params: &QList<f64>) -> QString {
    let id = kind.to_string();
    let values: Vec<f64> = params.into_iter().copied().collect();
    pictura_filters::catalogue::descriptor(&id)
        .and_then(|spec| spec.warning(&values))
        .map(QString::from)
        .unwrap_or_default()
}

/// Read the active pixel layer's in-tree watermark. The reader inspects the
/// layer's own buffer, so embed and read share the layer's origin.
pub(super) fn read_watermark(view: &PictureView) -> ffi::WatermarkRow {
    let rust = view.rust();
    let payload = rust.session.doc.as_ref().and_then(|doc| {
        let layer = active_pixel_layer(doc, rust.layer_target.single())?;
        let buffer = layer_buffer(layer)?;
        pictura_filters::digimarc::read(&buffer)
    });
    match payload {
        Some(payload) => ffi::WatermarkRow {
            found: true,
            kind: QString::from(match payload.kind {
                pictura_filters::WatermarkKind::ImageId => "Image ID",
                pictura_filters::WatermarkKind::TransactionId => "Transaction ID",
            }),
            creator_id: payload.creator_id as i32,
            id: payload.id as i32,
        },
        None => ffi::WatermarkRow {
            found: false,
            kind: QString::default(),
            creator_id: 0,
            id: 0,
        },
    }
}

pub(super) fn filter_picture_frame_uses_lines(frame: i32) -> bool {
    pictura_filters::uses_lines(frame.max(1) as u32)
}

pub(super) fn filter_last_error(view: Pin<&mut PictureView>) -> QString {
    view.rust()
        .filter_error
        .as_deref()
        .map(QString::from)
        .unwrap_or_default()
}

// The Filter Gallery: preview and commit a stack of filters on the active
// layer through the same snapshot/preview/commit core as a single filter, and
// render one filter onto a small image for a gallery thumbnail.

pub(super) fn run_stack(
    mut view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
    commit: bool,
    section: Option<pictura_core::PsdRect>,
) -> bool {
    if let Some(reason) = native_target_refusal(view.rust())
        .or_else(|| depth_refusal("cutout", view.rust().session.doc.as_ref()))
    {
        view.as_mut().rust_mut().filter_error = Some(reason);
        return false;
    }
    let params_v: Vec<f64> = params.into_iter().copied().collect();
    let kind_list: Vec<String> = QList::<QString>::from(kinds)
        .iter()
        .map(|k| k.to_string())
        .collect();
    if let Some(applied) = smart_apply::route_stack(
        view.as_mut(),
        &kind_list,
        &params_v,
        commit,
        "Filter Gallery",
    ) {
        return applied;
    }
    let Some(filters) = resolve_stack(kinds, &params_v) else {
        view.as_mut().rust_mut().filter_error =
            Some("the gallery stack has an unknown filter or wrong parameters".to_string());
        return false;
    };
    if commit && filters.is_empty() {
        return false;
    }
    let fade_capture = commit
        .then(|| crate::cxxqt_object::fade::capture(view.rust()))
        .flatten();
    let region = {
        let mut rust = view.as_mut().rust_mut();
        apply_op_active_region(
            &mut rust,
            &ActiveOp::Filters(filters),
            commit,
            section,
            false,
        )
    };
    let Some(region) = region else {
        return false;
    };
    let outcome = match region {
        Some(rect) => Edit::regions(vec![rect], false),
        None => Edit::Full,
    };
    if commit {
        view.as_mut().edit("Filter Gallery", |_| outcome);
        if let Some(capture) = fade_capture {
            crate::cxxqt_object::fade::record(
                &mut view.as_mut().rust_mut(),
                capture,
                "Filter Gallery",
            );
        }
    } else {
        view.as_mut().preview(|_| outcome);
    }
    true
}

pub(super) fn filter_stack_preview(
    mut view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
) -> bool {
    let visible = pictura_core::PsdRect {
        top: y,
        left: x,
        bottom: y + h.max(0),
        right: x + w.max(0),
    };
    let positional = QList::<QString>::from(kinds)
        .iter()
        .any(|k| filter_preview_needs_whole_layer(&k.to_string()));
    let shown = run_stack(
        view.as_mut(),
        kinds,
        params,
        false,
        (!positional).then_some(visible),
    );
    if !shown {
        {
            let mut rust = view.as_mut().rust_mut();
            let _ = cancel_filter_preview(&mut rust);
        }
        view.as_mut().recomposite();
    }
    shown
}

pub(super) fn apply_filter_stack(
    view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
) -> bool {
    run_stack(view, kinds, params, true, None)
}

#[allow(clippy::too_many_arguments)]
pub(super) fn filter_gallery_preview(
    view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    scale: f64,
) -> QImage {
    gallery_preview(view, kinds, params, x, y, w, h, scale, false)
}

#[allow(clippy::too_many_arguments)]
pub(super) fn filter_gallery_preview_with_source(
    view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    scale: f64,
) -> QImage {
    gallery_preview(view, kinds, params, x, y, w, h, scale, true)
}

#[allow(clippy::too_many_arguments)]
fn gallery_preview(
    mut view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    scale: f64,
    use_worker: bool,
) -> QImage {
    {
        let rust = view.rust();
        let Some(doc) = rust.session.doc.as_ref() else {
            return QImage::default();
        };
        if depth_refusal("cutout", Some(doc)).is_some() || native_target_refusal(rust).is_some() {
            return QImage::default();
        }
    }
    let region = pictura_core::PsdRect {
        top: y,
        left: x,
        bottom: y.saturating_add(h.max(0)),
        right: x.saturating_add(w.max(0)),
    };
    if smart_apply::on_smart_object(view.rust()) {
        let names: Vec<String> = QList::<QString>::from(kinds)
            .iter()
            .map(ToString::to_string)
            .collect();
        let values: Vec<f64> = params.into_iter().copied().collect();
        let steps = if names.is_empty() && values.is_empty() {
            Vec::new()
        } else {
            let Some(steps) = smart_apply::stack_steps(&names, &values) else {
                if use_worker {
                    filter_smart_preview_cancel(view);
                }
                return QImage::default();
            };
            steps
        };
        let output = if use_worker {
            super::smart_proxy::smart_proxy_with_worker(
                &mut view.as_mut().rust_mut(),
                &steps,
                true,
                region,
                scale,
            )
        } else {
            canvas_proxy::smart_proxy_buffer(view.rust(), &steps, true, region, scale)
        };
        return output.map_or_else(QImage::default, |buffer| buffer_to_image(&buffer));
    }
    if use_worker {
        filter_smart_preview_cancel(view.as_mut());
    }
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return QImage::default();
    };
    let selection = rust.session.selection.as_ref().map(|s| s.coverage());
    let Some(proxy) = pictura_render::FilterProxy::new(doc, selection.as_ref(), region, scale)
    else {
        return QImage::default();
    };
    let scaled = scaled_stack_params(kinds, params, scale);
    let filtered = match (resolve_stack(kinds, &scaled), rust.layer_target.single()) {
        (Some(filters), Some(path)) => proxy.render(path, &filters, rust.gpu_compute).ok(),
        _ => None,
    };
    filtered
        .or_else(|| proxy.render("", &[], false).ok())
        .map_or_else(QImage::default, |buffer| buffer_to_image(&buffer))
}

pub(super) fn filter_gallery_ready_display_crop(
    view: &PictureView,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
) -> QImage {
    let rust = view.rust();
    if !smart_apply::on_smart_object(rust) {
        return QImage::default();
    }
    let rect = PsdRect {
        top: y,
        left: x,
        bottom: y.saturating_add(h.max(0)),
        right: x.saturating_add(w.max(0)),
    };
    rust.ready_gallery_crop(rect)
        .map_or_else(QImage::default, |(crop, _)| level_display_image(&crop))
}

pub(super) fn filter_smart_preview_pending(view: &PictureView) -> bool {
    view.rust().filter_jobs.smart_source.pending()
}

pub(super) fn filter_smart_preview_cancel(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().filter_jobs.smart_source.discard();
}

pub(super) fn filter_smart_preview_force_cold(mut view: Pin<&mut PictureView>, enable: bool) {
    let mut rust = view.as_mut().rust_mut();
    let source = &mut rust.filter_jobs.smart_source;
    source.discard();
    source.force_cold = enable;
}

pub(super) fn filter_thumbnail(
    rgba: &QByteArray,
    width: i32,
    height: i32,
    kind: &QString,
    params: &QList<f64>,
    scale: f64,
) -> QImage {
    if !super::super::filter_map::is_filter_command(&kind.to_string()) {
        return QImage::default();
    }
    let params: Vec<f64> = params.into_iter().copied().collect();
    let params =
        super::super::filter_map::descriptor::scale_pixel_params(&kind.to_string(), &params, scale);
    let (Ok(w), Ok(h)) = (u32::try_from(width), u32::try_from(height)) else {
        return QImage::default();
    };
    let Some(filter) = filter_from_kind_params(&kind.to_string(), &params) else {
        return QImage::default();
    };
    let Some(mut buffer) = rgba_to_buffer(rgba.as_slice(), w, h) else {
        return QImage::default();
    };
    if pictura_filters::apply(&filter, &mut buffer).is_err() {
        return QImage::default();
    }
    buffer_to_image(&buffer)
}

/// The Pictura Raw dialog's photo information: `key\tvalue` rows for the
/// pending raw file or the open document.
pub(super) fn photo_info(view: &PictureView) -> QStringList {
    let rust = view.rust();
    let mut rows: Vec<(String, String)> = Vec::new();
    if let Some(pending) = rust.pending_raw.as_ref() {
        let info = &pending.info;
        rows.push(("name".into(), info.name.clone()));
        rows.push(("width".into(), info.width.to_string()));
        rows.push(("height".into(), info.height.to_string()));
        rows.push(("depth".into(), "16".into()));
        rows.push(("ppi".into(), format_ppi(info.ppi)));
        rows.push(("profile".into(), "sRGB".into()));
        if info.file_size > 0 {
            rows.push(("file_size".into(), info.file_size.to_string()));
        }
        for (key, value) in &info.exposure {
            rows.push(((*key).to_string(), value.clone()));
        }
    } else if let Some(doc) = rust.session.doc.as_ref() {
        let name = rust
            .path
            .as_deref()
            .map(file_name)
            .unwrap_or_else(|| "Untitled".to_string());
        rows.push(("name".into(), name));
        rows.push(("width".into(), doc.width.to_string()));
        rows.push(("height".into(), doc.height.to_string()));
        rows.push(("depth".into(), document_depth(doc).to_string()));
        let ppi = pictura_codec::document_resolution(doc).map(|resolution| resolution.ppi);
        rows.push(("ppi".into(), format_ppi(ppi)));
        let profile = doc
            .source
            .working_profile()
            .as_deref()
            .and_then(pictura_codec::profile_description)
            .unwrap_or_else(|| "sRGB".to_string());
        rows.push(("profile".into(), profile));
        let exif = pictura_codec::read_metadata(doc).exif;
        for (key, value) in pictura_codec::camera_exposure_rows(&exif) {
            rows.push((key.to_string(), value));
        }
        if let Some(path) = rust.path.as_deref() {
            if let Ok(metadata) = std::fs::metadata(path) {
                rows.push(("file_size".into(), metadata.len().to_string()));
            }
        }
    }
    rows.into_iter()
        .map(|(key, value)| QString::from(format!("{key}\t{value}")))
        .collect()
}

fn file_name(path: &str) -> String {
    std::path::Path::new(path)
        .file_name()
        .map(|name| name.to_string_lossy().into_owned())
        .unwrap_or_default()
}

fn format_ppi(ppi: Option<f64>) -> String {
    let ppi = ppi.filter(|value| *value > 0.0).unwrap_or(72.0);
    if ppi.fract().abs() < 1e-6 {
        format!("{} ppi", ppi as i64)
    } else {
        format!("{ppi:.1} ppi")
    }
}

fn document_depth(doc: &Document) -> i32 {
    let depth = if doc.retains_source_depth() {
        doc.source.depth().unwrap_or(doc.depth)
    } else {
        doc.depth
    };
    match depth {
        BitDepth::Eight => 8,
        BitDepth::Sixteen => 16,
        BitDepth::ThirtyTwo => 32,
        BitDepth::One => 1,
    }
}

/// Packed RGBA bytes as a planar four-channel buffer.
pub(super) fn rgba_to_buffer(rgba: &[u8], width: u32, height: u32) -> Option<PixelBuffer> {
    let n = width as usize * height as usize;
    if n == 0 || rgba.len() != n * 4 {
        return None;
    }
    let mut buffer = PixelBuffer::new(width, height, 4);
    for (i, px) in rgba.as_chunks::<4>().0.iter().enumerate() {
        for (c, &v) in px.iter().enumerate() {
            buffer.data[c * n + i] = v;
        }
    }
    Some(buffer)
}

/// Run `f` on `doc` with the layer at `path` hidden, then restore its own
/// visibility. `None` when the path does not resolve.
fn with_hidden<R>(doc: &mut Document, path: &str, f: impl FnOnce(&Document) -> R) -> Option<R> {
    let was_visible = pictura_render::resolve_path(doc, path)?.visible;
    pictura_render::resolve_path_mut(doc, path)?.visible = false;
    let out = f(doc);
    if let Some(layer) = pictura_render::resolve_path_mut(doc, path) {
        layer.visible = was_visible;
    }
    Some(out)
}

/// `rect` of the document's composite with the layer at `path` hidden,
/// composited for `rect` alone (clipped to the canvas), so a dialog backdrop
/// costs its frame, not the document (#1274). The buffer and the clipped
/// rect; `None` when the path does not resolve or `rect` misses the canvas.
pub(super) fn hidden_layer_region(
    doc: &mut Document,
    path: &str,
    rect: PsdRect,
) -> Option<(PixelBuffer, PsdRect)> {
    let clipped = PsdRect {
        top: rect.top.max(0),
        left: rect.left.max(0),
        bottom: rect.bottom.min(doc.height as i32),
        right: rect.right.min(doc.width as i32),
    };
    if clipped.width() <= 0 || clipped.height() <= 0 {
        return None;
    }
    with_hidden(doc, path, |doc| {
        (pictura_render::composite_region(doc, clipped), clipped)
    })
}

/// The whole document's composite with the layer at `path` hidden, in sRGB as
/// packed RGBA8888: composited band by band into that one buffer (#1274).
pub(super) fn hidden_layer_rgba(doc: &mut Document, path: &str) -> Option<Vec<u8>> {
    with_hidden(doc, path, |doc| {
        let w = doc.width as usize;
        let mut rgba = vec![0u8; w * doc.height as usize * 4];
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        };
        pictura_render::stream_composite(doc, whole, pictura_core::TILE as u32, |offset, band| {
            let bytes = buffer_to_rgba_bytes(&pictura_codec::buffer_to_srgb(doc, &band));
            let at = offset as usize * w * 4;
            rgba[at..at + bytes.len()].copy_from_slice(&bytes);
        });
        rgba
    })
}

pub(super) fn filter_proxy_composite(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
    max_edge: i32,
) -> QImage {
    let Ok(max_edge) = u32::try_from(max_edge) else {
        return QImage::default();
    };
    let params: Vec<f64> = params.into_iter().copied().collect();
    if native_target_refusal(view.rust()).is_some()
        || !filter_params_allowed(&kind.to_string(), &params, view.rust().session.doc.as_ref())
    {
        return QImage::default();
    }
    if smart_apply::on_smart_object(view.rust()) {
        if view.rust().modal_transform_blocks_edit() || view.rust().document_job_pending() {
            filter_smart_preview_cancel(view.as_mut());
            return QImage::default();
        }
    } else {
        filter_smart_preview_cancel(view.as_mut());
        view.as_mut().settle_pending_composite();
    }
    let mut rust = view.as_mut().rust_mut();
    pane_buffer(&mut rust, &kind.to_string(), &params, max_edge)
        .map_or_else(QImage::default, |buffer| {
            premultiplied_display_image(&buffer)
        })
}

pub(super) fn filter_canvas_proxy(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    scale: f64,
) -> QImage {
    let params: Vec<f64> = params.into_iter().copied().collect();
    view.as_mut().settle_pending_composite();
    let Some(filter) = filter_from_kind_params(&kind.to_string(), &params) else {
        return QImage::default();
    };
    let region = pictura_core::PsdRect {
        top: y,
        left: x,
        bottom: y + h.max(0),
        right: x + w.max(0),
    };
    let mut rust = view.as_mut().rust_mut();
    canvas_proxy_buffer(&mut rust, &filter, region, scale).map_or_else(QImage::default, |buffer| {
        premultiplied_display_image(&buffer)
    })
}

pub(super) fn filter_canvas_proxy_release(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().canvas_proxy = None;
}

pub(super) fn filter_kind_positional(kind: &QString) -> bool {
    filter_preview_needs_whole_layer(&kind.to_string())
}

pub(super) fn filter_displace_map_load(path: &QString) -> i32 {
    match displace_maps::load(&path.to_string()) {
        Ok(id) => id as i32,
        Err(reason) => {
            eprintln!("pictura: displacement map refused: {reason}");
            0
        }
    }
}

pub(super) fn filter_lens_blur_depth(view: &PictureView, source: i32) -> i32 {
    let rust = view.rust();
    match lens_blur_depths::materialize(rust, source) {
        Some(map) => lens_blur_depths::register(map) as i32,
        None => 0,
    }
}

#[cfg(test)]
mod tests;
