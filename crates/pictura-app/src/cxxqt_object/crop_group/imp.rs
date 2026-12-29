use super::*;

use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::{document_resolution, set_document_resolution, Resolution};
use pictura_core::{Document, DocumentSlice, GuideOrientation, PsdRect};

pub(super) fn perspective_crop_commit(mut view: Pin<&mut PictureView>, quad: &[f64]) -> bool {
    perspective_crop_commit_sized(view.as_mut(), quad, 0, 0)
}

pub(super) fn perspective_crop_commit_sized(
    mut view: Pin<&mut PictureView>,
    quad: &[f64],
    out_w: i32,
    out_h: i32,
) -> bool {
    let [x0, y0, x1, y1, x2, y2, x3, y3] = *quad else {
        return false;
    };
    let corners = [(x0, y0), (x1, y1), (x2, y2), (x3, y3)];
    let cropped = {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        if !pictura_render::perspective_crop_sized(doc, corners, out_w, out_h) {
            return false;
        }
        // Canvas dimensions changed, so the old selection no longer maps.
        rust.session.clear_geometry_selection();
        true
    };
    if cropped {
        view.as_mut().edit("Perspective Crop", |_| Edit::Full);
    }
    cropped
}

pub(super) fn crop_to(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    delete_cropped: bool,
    fill_rgb: i32,
    label: &QString,
) -> bool {
    if width < 1 || height < 1 {
        return false;
    }
    {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        if !apply_crop(doc, x, y, width, height, delete_cropped, fill_rgb) {
            return false;
        }
        // Canvas dimensions changed, so the old selection no longer maps.
        rust.session.clear_geometry_selection();
    }
    view.as_mut().edit(&crop_label(label), |_| Edit::Full);
    true
}

/// The history name of a Crop tool commit: the caller's label (the guide
/// overlay, e.g. "Crop: Rule of Thirds"), or plain "Crop".
pub(super) fn crop_label(label: &QString) -> String {
    if label.is_empty() {
        "Crop".to_owned()
    } else {
        label.to_string()
    }
}

/// Crop `doc` to the `width`×`height` rect at `(x, y)`. Inside the canvas the
/// rect is clamped (the classic path); beyond it the canvas grows and the added
/// area is filled with the Background layer's colour when `fill_rgb` is a
/// 0xRRGGBB value (ignored without a Background layer). Discards the pixels
/// outside the new canvas when `delete_cropped`.
pub(super) fn apply_crop(
    doc: &mut Document,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    delete_cropped: bool,
    fill_rgb: i32,
) -> bool {
    let grows = x < 0 || y < 0 || x + width > doc.width as i32 || y + height > doc.height as i32;
    if grows {
        // Grow and fill a copy that shares the planes, so a refused Background
        // extension (#1294) refuses the crop instead of leaving it transparent.
        let mut next = doc.clone();
        if !pictura_render::crop_document_grow(&mut next, x, y, width as u32, height as u32) {
            return false;
        }
        if fill_rgb >= 0 {
            let fill = [
                (fill_rgb >> 16) as u8,
                (fill_rgb >> 8) as u8,
                fill_rgb as u8,
            ];
            if pictura_render::extend_background(&mut next, fill).is_err() {
                return false;
            }
        }
        *doc = next;
    } else if !pictura_render::crop_document(doc, x, y, width as u32, height as u32) {
        return false;
    }
    if delete_cropped {
        pictura_render::delete_cropped_pixels(doc);
    }
    true
}

/// Resample `doc` to exactly `out_w`×`out_h` with Bicubic and write the
/// requested resolution. Bicubic is the documented General-preference default;
/// there is no General interpolation preference to read yet.
fn write_resample_target(
    doc: &mut Document,
    out_w: i32,
    out_h: i32,
    ppi: f64,
    per_cm: bool,
) -> bool {
    if out_w < 1 || out_h < 1 || !ppi.is_finite() || ppi <= 0.0 {
        return false;
    }
    if (out_w as u32, out_h as u32) != (doc.width, doc.height)
        && pictura_render::resize_document(
            doc,
            out_w as u32,
            out_h as u32,
            pictura_render::Resample::Bicubic,
        )
        .is_err()
    {
        return false;
    }
    let wanted = Resolution { ppi, per_cm };
    let needed = document_resolution(doc)
        .is_none_or(|current| (current.ppi - ppi).abs() > 1e-6 || current.per_cm != per_cm);
    if needed {
        set_document_resolution(doc, wanted);
    }
    true
}

pub(super) fn crop_to_resampled(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    delete_cropped: bool,
    fill_rgb: i32,
    out_w: i32,
    out_h: i32,
    ppi: f64,
    per_cm: bool,
    label: &QString,
) -> bool {
    if width < 1 || height < 1 || out_w < 1 || out_h < 1 || !ppi.is_finite() || ppi <= 0.0 {
        return false;
    }
    {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        let mut next = doc.clone();
        if !apply_crop(&mut next, x, y, width, height, delete_cropped, fill_rgb)
            || !write_resample_target(&mut next, out_w, out_h, ppi, per_cm)
        {
            return false;
        }
        *doc = next;
        // Canvas dimensions changed, so the old selection no longer maps.
        rust.session.clear_geometry_selection();
    }
    view.as_mut().edit(&crop_label(label), |_| Edit::Full);
    true
}

pub(super) fn straighten_crop(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    angle: f64,
    pivot_x: f64,
    pivot_y: f64,
    delete_cropped: bool,
    fill_rgb: i32,
    label: &QString,
) -> bool {
    if width < 1 || height < 1 {
        return false;
    }
    let cropped = {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        let pivot = (pivot_x, pivot_y);
        let Some((ox, oy)) =
            pictura_render::rotate_document_in_offset(doc.width, doc.height, angle, pivot)
        else {
            return false;
        };
        // On a copy, so a refused crop does not leave the document rotated.
        let mut next = doc.clone();
        if !pictura_render::rotate_document_in(&mut next, angle, pivot) {
            return false;
        }
        let nx = (x as f64 + ox).round() as i32;
        let ny = (y as f64 + oy).round() as i32;
        if !apply_crop(&mut next, nx, ny, width, height, delete_cropped, fill_rgb) {
            return false;
        }
        *doc = next;
        // Canvas dimensions changed, so the old selection no longer maps.
        rust.session.clear_geometry_selection();
        true
    };
    if cropped {
        view.as_mut().edit(&crop_label(label), |_| Edit::Full);
    }
    cropped
}

pub(super) fn straighten_crop_resampled(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    angle: f64,
    pivot_x: f64,
    pivot_y: f64,
    delete_cropped: bool,
    fill_rgb: i32,
    out_w: i32,
    out_h: i32,
    ppi: f64,
    per_cm: bool,
    label: &QString,
) -> bool {
    if width < 1 || height < 1 || out_w < 1 || out_h < 1 || !ppi.is_finite() || ppi <= 0.0 {
        return false;
    }
    let cropped = {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        let pivot = (pivot_x, pivot_y);
        let Some((ox, oy)) =
            pictura_render::rotate_document_in_offset(doc.width, doc.height, angle, pivot)
        else {
            return false;
        };
        let mut next = doc.clone();
        if !pictura_render::rotate_document_in(&mut next, angle, pivot) {
            return false;
        }
        let nx = (x as f64 + ox).round() as i32;
        let ny = (y as f64 + oy).round() as i32;
        if !apply_crop(&mut next, nx, ny, width, height, delete_cropped, fill_rgb)
            || !write_resample_target(&mut next, out_w, out_h, ppi, per_cm)
        {
            return false;
        }
        *doc = next;
        rust.session.clear_geometry_selection();
        true
    };
    if cropped {
        view.as_mut().edit(&crop_label(label), |_| Edit::Full);
    }
    cropped
}

pub(super) fn perspective_crop_refusal_reason(view: &PictureView) -> QString {
    view.rust()
        .session
        .doc
        .as_ref()
        .and_then(pictura_render::perspective_crop_refusal)
        .map(QString::from)
        .unwrap_or_default()
}

/// The union of every layer's rect (recursively) as `"left top right bottom"`,
/// or empty without a document.
pub(super) fn composite_bounds(view: &PictureView) -> QString {
    fn union(layers: &[pictura_core::Layer], acc: &mut Option<PsdRect>) {
        for layer in layers {
            *acc = Some(acc.map_or(layer.rect, |r| r.union(layer.rect)));
            union(layer.children(), acc);
        }
    }
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return QString::default();
    };
    let mut acc: Option<PsdRect> = None;
    union(&doc.layers, &mut acc);
    acc.map_or_else(QString::default, |r| {
        QString::from(format!("{} {} {} {}", r.left, r.top, r.right, r.bottom))
    })
}

pub(super) fn slices(view: &PictureView) -> Vec<pictura_render::Slice> {
    view.rust()
        .session
        .doc
        .as_ref()
        .map(pictura_render::resolve_slices)
        .unwrap_or_default()
}

pub(super) fn slice_count(view: &PictureView) -> i32 {
    slices(view).len() as i32
}

pub(super) fn slice_at(view: &PictureView, index: i32) -> Vec<i32> {
    let slices = slices(view);
    let Some(slice) = usize::try_from(index).ok().and_then(|i| slices.get(i)) else {
        return Vec::new();
    };
    slice_fields(slice).to_vec()
}

pub(super) fn resolved_slice_fields(view: &PictureView) -> Vec<i32> {
    slices(view).iter().flat_map(slice_fields).collect()
}

fn slice_fields(slice: &pictura_render::Slice) -> [i32; 6] {
    [
        slice.rect.left,
        slice.rect.top,
        slice.rect.width(),
        slice.rect.height(),
        slice.number as i32,
        slice.user_index.map_or(-1, |i| i as i32),
    ]
}

pub(super) fn add_user_slice(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
) -> i32 {
    let added = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => pictura_render::add_slice(doc, rect_of(x, y, width, height)),
        None => None,
    };
    let Some(index) = added else {
        return -1;
    };
    view.as_mut().edit("Slice", |_| Edit::Meta);
    index as i32
}

pub(super) fn rect_of(x: i32, y: i32, width: i32, height: i32) -> PsdRect {
    PsdRect {
        top: y,
        left: x,
        bottom: y.saturating_add(height.max(0)),
        right: x.saturating_add(width.max(0)),
    }
}

pub(super) fn set_user_slice(
    mut view: Pin<&mut PictureView>,
    index: i32,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
) -> bool {
    let Ok(index) = usize::try_from(index) else {
        return false;
    };
    let rect = rect_of(x, y, width, height);
    matches!(
        view.as_mut().edit("Edit Slice", |rust| {
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            if doc
                .slices
                .get(index)
                .is_some_and(|slice| slice.rect == rect)
                || !pictura_render::set_slice(doc, index, rect)
            {
                return Edit::None;
            }
            Edit::Meta
        }),
        Edit::Meta
    )
}

pub(super) fn user_slice_count(view: &PictureView) -> i32 {
    view.rust()
        .session
        .doc
        .as_ref()
        .map_or(0, |doc| doc.slices.len() as i32)
}

pub(super) fn user_slice_no_image(view: &PictureView, index: i32) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| no_image_slice(doc, index))
}

fn no_image_slice(doc: &Document, index: i32) -> bool {
    usize::try_from(index)
        .ok()
        .and_then(|i| doc.slices.get(i))
        .is_some_and(|slice| slice.no_image)
}

fn interior_guide(doc: &Document, vertical: bool, position: f64) -> Option<i32> {
    let edge = position.round();
    let limit = if vertical { doc.width } else { doc.height };
    (edge > 0.0 && edge < limit as f64).then_some(edge as i32)
}

pub(super) fn slice_guides_available(view: &PictureView) -> bool {
    view.rust().session.doc.as_ref().is_some_and(|doc| {
        doc.guides.iter().any(|guide| {
            interior_guide(
                doc,
                guide.orientation == GuideOrientation::Vertical,
                guide.position,
            )
            .is_some()
        })
    })
}

pub(super) fn slices_from_guides(view: Pin<&mut PictureView>) -> bool {
    matches!(
        view.edit("Slices From Guides", |rust| {
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            let mut columns = vec![0, doc.width as i32];
            let mut rows = vec![0, doc.height as i32];
            for guide in &doc.guides {
                let vertical = guide.orientation == GuideOrientation::Vertical;
                if let Some(position) = interior_guide(doc, vertical, guide.position) {
                    if vertical {
                        columns.push(position);
                    } else {
                        rows.push(position);
                    }
                }
            }
            if columns.len() == 2 && rows.len() == 2 {
                return Edit::None;
            }
            columns.sort_unstable();
            columns.dedup();
            rows.sort_unstable();
            rows.dedup();
            let mut slices = Vec::new();
            if slices
                .try_reserve_exact((columns.len() - 1).saturating_mul(rows.len() - 1))
                .is_err()
            {
                return Edit::None;
            }
            for y in rows.windows(2) {
                for x in columns.windows(2) {
                    slices.push(DocumentSlice {
                        rect: rect_of(x[0], y[0], x[1] - x[0], y[1] - y[0]),
                        ..Default::default()
                    });
                }
            }
            if doc.slices == slices {
                return Edit::None;
            }
            doc.slices = slices;
            Edit::Meta
        }),
        Edit::Meta
    )
}

pub(super) fn clear_user_slices(mut view: Pin<&mut PictureView>) -> bool {
    matches!(
        view.as_mut().edit("Clear Slices", |rust| {
            if rust
                .session
                .doc
                .as_mut()
                .is_some_and(pictura_render::clear_slices)
            {
                Edit::Meta
            } else {
                Edit::None
            }
        }),
        Edit::Meta
    )
}

pub(super) fn remove_user_slice(mut view: Pin<&mut PictureView>, index: i32) -> bool {
    let Ok(index) = usize::try_from(index) else {
        return false;
    };
    let removed = match view.as_mut().rust_mut().session.doc.as_mut() {
        Some(doc) => pictura_render::remove_slice(doc, index),
        None => false,
    };
    if removed {
        view.as_mut().edit("Delete Slice", |_| Edit::Meta);
    }
    removed
}

pub struct ScanPhotos {
    documents: Vec<Document>,
    error: String,
    _memory: Vec<pictura_core::memory::Reservation<'static>>,
}

fn scan_failure(message: &str) -> Box<ScanPhotos> {
    Box::new(ScanPhotos {
        documents: Vec::new(),
        error: message.into(),
        _memory: Vec::new(),
    })
}

pub(super) fn scan_photos_prepare(
    view: &PictureView,
    selected_only: bool,
    fail_after: i32,
) -> Box<ScanPhotos> {
    use crate::cxxqt_object::image_view::current_buffer;
    use pictura_core::{BitDepth, ColorMode};
    let rust = view.rust();
    let Some(source) = rust.session.doc.as_ref() else {
        return scan_failure("No active document.");
    };
    let complex = source.layers.len() > 1
        || source.layers.iter().any(|layer| {
            !matches!(layer.content(), pictura_core::LayerContent::Pixel)
                || layer.mask.is_some()
                || layer.vector_mask.is_some()
                || layer.clipping
                || layer.blend != pictura_core::BlendMode::Normal
                || layer.knockout != pictura_core::Knockout::None
                || layer.blend_interior
                || !layer.restricted_channels.is_empty()
                || layer.blend_if.is_some()
                || !layer.extra_blocks().is_empty()
        });
    if complex {
        return scan_failure("Flatten a copy of this document before splitting the scan.");
    }
    let Some(working) = u64::from(source.width)
        .checked_mul(u64::from(source.height))
        .and_then(|pixels| pixels.checked_mul(32))
    else {
        return scan_failure("The scan is too large.");
    };
    let Ok(_working) = pictura_core::memory::governor().reserve(working, "scan composite") else {
        return scan_failure("Not enough memory to split the scan.");
    };
    let buffer = current_buffer(source, false);
    let buffer = pictura_codec::buffer_to_srgb(source, &buffer);
    let Ok(mut photos) =
        pictura_ops::scan::detect_photos_with_refusal_for_test(&buffer, fail_after == -2)
    else {
        return scan_failure("The scan could not be processed.");
    };
    if selected_only {
        let Some(selection) = rust.session.selection.as_ref().map(|s| s.coverage()) else {
            return scan_failure("Select one photo first.");
        };
        photos.retain(|p| {
            let (sin, cos) = p.angle.to_radians().sin_cos();
            let radius = p.width.hypot(p.height) / 2.0 + 1.0;
            let x0 = (p.center_x - radius).floor().max(0.0) as i32;
            let y0 = (p.center_y - radius).floor().max(0.0) as i32;
            let x1 = (p.center_x + radius).ceil().min(buffer.width as f64) as i32;
            let y1 = (p.center_y + radius).ceil().min(buffer.height as f64) as i32;
            (y0..y1).any(|y| {
                (x0..x1).any(|x| {
                    let (dx, dy) = (x as f64 - p.center_x, y as f64 - p.center_y);
                    (dx * cos + dy * sin).abs() <= p.width / 2.0
                        && (-dx * sin + dy * cos).abs() <= p.height / 2.0
                        && selection.sample(x, y) != 0
                })
            })
        });
        if photos.len() != 1 {
            return scan_failure("Select exactly one detected photo.");
        }
    }
    if photos.is_empty() {
        return scan_failure("No photos were detected.");
    }
    let mut documents = Vec::new();
    let mut reservations = Vec::new();
    for photo in photos {
        if fail_after >= 0 && documents.len() == fail_after as usize {
            return scan_failure("Could not stage all photo documents.");
        }
        let (w, h) = (photo.width.round() as u32, photo.height.round() as u32);
        let Some(bytes) = (w as usize)
            .checked_mul(h as usize)
            .and_then(|n| n.checked_mul(4))
        else {
            return scan_failure("A photo is too large.");
        };
        if w == 0 || h == 0 {
            return scan_failure("A photo has no area.");
        }
        let Some(cost) = u64::from(w)
            .checked_mul(u64::from(h))
            .and_then(|pixels| pixels.checked_mul(32))
            .and_then(|bytes| bytes.checked_add(65_536))
        else {
            return scan_failure("A photo is too large.");
        };
        let memory = if fail_after == -3 && documents.len() == 1 {
            Err(pictura_core::memory::MemoryError::Insufficient {
                purpose: "scan photo",
                bytes: cost,
            })
        } else {
            pictura_core::memory::governor().reserve(cost, "scan photo")
        };
        let Ok(memory) = memory else {
            return scan_failure("Not enough memory to split the scan.");
        };
        reservations.push(memory);
        let mut rgba = Vec::new();
        if rgba.try_reserve_exact(bytes).is_err() {
            return scan_failure("Not enough memory to split the scan.");
        }
        let (sin, cos) = photo.angle.to_radians().sin_cos();
        let plane = buffer.pixel_count();
        for y in 0..h {
            for x in 0..w {
                let (u, v) = (
                    x as f64 + 0.5 - w as f64 / 2.0,
                    y as f64 + 0.5 - h as f64 / 2.0,
                );
                let sx = (photo.center_x + u * cos - v * sin).clamp(0.0, (buffer.width - 1) as f64);
                let sy =
                    (photo.center_y + u * sin + v * cos).clamp(0.0, (buffer.height - 1) as f64);
                let (x0, y0) = (sx.floor() as usize, sy.floor() as usize);
                let (x1, y1) = (
                    (x0 + 1).min(buffer.width as usize - 1),
                    (y0 + 1).min(buffer.height as usize - 1),
                );
                let (fx, fy) = (sx - x0 as f64, sy - y0 as f64);
                for c in 0..4 {
                    let source_channel = match (buffer.channels, c) {
                        (1, 0..=2) | (2, 0..=2) => Some(0),
                        (2, 3) => Some(1),
                        (3, 0..=2) | (4, 0..=3) => Some(c),
                        _ => None,
                    };
                    let Some(channel) = source_channel else {
                        rgba.push(255);
                        continue;
                    };
                    let at = |x: usize, y: usize| {
                        f64::from(buffer.data[channel * plane + y * buffer.width as usize + x])
                    };
                    let value = (at(x0, y0) * (1.0 - fx) + at(x1, y0) * fx) * (1.0 - fy)
                        + (at(x0, y1) * (1.0 - fx) + at(x1, y1) * fx) * fy;
                    rgba.push(value.round().clamp(0.0, 255.0) as u8);
                }
            }
        }
        let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
        if pictura_render::add_raster_layer_from_rgba(&mut doc, "Photo", w, h, &rgba).is_empty() {
            return scan_failure("Could not create a photo document.");
        }
        pictura_render::DocumentComposite::new(&mut doc)
            .refresh(pictura_render::CompositeScope::Full, false);
        documents.push(doc);
    }
    Box::new(ScanPhotos {
        documents,
        error: String::new(),
        _memory: reservations,
    })
}

pub(super) fn scan_photos_error(result: &ScanPhotos) -> QString {
    QString::from(result.error.as_str())
}
pub(super) fn scan_photos_count(result: &ScanPhotos) -> u32 {
    result.documents.len() as u32
}
pub(super) fn scan_photos_install(
    result: &ScanPhotos,
    index: u32,
    mut target: Pin<&mut PictureView>,
) -> bool {
    let Some(doc) = result.documents.get(index as usize) else {
        return false;
    };
    {
        let mut rust = target.as_mut().rust_mut();
        rust.replace_document(
            Some(doc.clone()),
            Default::default(),
            Default::default(),
            None,
        );
        rust.select_only_layer("0");
    }
    target
        .as_mut()
        .edit("Crop And Straighten Photos", |_| Edit::Full);
    target.as_mut().session_cancelled();
    true
}

#[cfg(test)]
mod tests {
    use super::{apply_crop, no_image_slice};
    use pictura_core::{BitDepth, ColorMode, Document, DocumentSlice, LayerStack, PsdRect};

    fn background_doc() -> Document {
        let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        let mut layer = crate::cxxqt_object::tests::pixel_layer("Background", 4, 4, (9, 9, 9));
        layer.background = true;
        doc.layers = LayerStack::from_layers(vec![layer]);
        doc
    }

    #[test]
    fn only_a_no_image_slice_reports_no_image() {
        let mut doc = background_doc();
        doc.slices = vec![
            DocumentSlice::default(),
            DocumentSlice {
                no_image: true,
                ..DocumentSlice::default()
            },
        ];
        let reported: Vec<bool> = [-1, 0, 1, 2]
            .into_iter()
            .map(|index| no_image_slice(&doc, index))
            .collect();
        assert_eq!(reported, [false, false, true, false]);
    }

    #[test]
    fn a_growing_crop_fills_the_background() {
        let mut doc = background_doc();
        assert!(apply_crop(&mut doc, -1, -1, 6, 6, false, 0xff0000));
        assert_eq!((doc.width, doc.height), (6, 6));
        let rect = doc.layers[0].rect;
        assert_eq!((rect.width(), rect.height()), (6, 6));
    }

    #[test]
    fn a_refused_background_fill_refuses_the_crop() {
        let mut doc = background_doc();
        pictura_core::memory::fail_next_plane_for_test();
        assert!(!apply_crop(&mut doc, -1, -1, 6, 6, false, 0xff0000));
        pictura_core::memory::clear_refusal();
        assert_eq!((doc.width, doc.height), (4, 4));
        let full = PsdRect {
            top: 0,
            left: 0,
            bottom: 4,
            right: 4,
        };
        assert_eq!(doc.layers[0].rect, full);
    }
}
