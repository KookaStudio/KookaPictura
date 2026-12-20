//! Capture the current selection as a native sampled brush.

use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::action_descriptor::{ActionClass, ActionDescriptor, ActionKey};
use pictura_codec::preset_library::{encode_native, Brush, Kind, Library, Payload, Preset};
use pictura_core::{Document, PsdRect};
use pictura_select::Selection;

use crate::cxxqt_object::state::PictureViewRust;

use super::PictureView;

#[cfg(test)]
mod tests;

const MAX_SAMPLE_SIDE: i32 = 2500;

fn bounds(rust: &PictureViewRust) -> Option<PsdRect> {
    let doc = rust.session.doc.as_ref()?;
    if rust.document_job_pending() || rust.modal_transform_blocks_edit() {
        return None;
    }
    let selected = rust.selection_mask_bounds()?;
    if rust.selection_bounds() != Some(selected) {
        return None;
    }
    let rect = selected.clip_to(doc.width, doc.height)?;
    (rect.width() <= MAX_SAMPLE_SIDE && rect.height() <= MAX_SAMPLE_SIDE).then_some(rect)
}

pub(super) fn selection_brush_valid(view: &PictureView) -> bool {
    bounds(view.rust()).is_some()
}

pub(super) fn selection_brush_preset(view: &PictureView, name: &QString) -> Vec<u8> {
    let rust = view.rust();
    let Some(rect) = bounds(rust) else {
        return Vec::new();
    };
    let (Some(doc), Some(selection)) = (rust.session.doc.as_ref(), rust.session.selection.as_ref())
    else {
        return Vec::new();
    };
    let pixels = rect.width() as u64 * rect.height() as u64;
    if !crate::cxxqt_object::helpers::memory_gate::admit_resident(pixels * 16).admitted() {
        return Vec::new();
    }
    capture(
        doc,
        selection,
        rust.layer_target.single(),
        rect,
        &name.to_string(),
    )
}

fn capture(
    doc: &Document,
    selection: &Selection,
    path: Option<&str>,
    rect: PsdRect,
    name: &str,
) -> Vec<u8> {
    let name = name.trim();
    if name.is_empty() {
        return Vec::new();
    }
    let unmasked = path
        .filter(|path| {
            pictura_render::resolve_path(doc, path)
                .and_then(|layer| layer.mask.as_ref())
                .is_some_and(|mask| !mask.disabled)
        })
        .map(|path| {
            let mut snapshot = doc.clone();
            if let Some(mask) = pictura_render::resolve_path_mut(&mut snapshot, path)
                .and_then(|layer| layer.mask.as_mut())
            {
                mask.disabled = true;
            }
            snapshot
        });
    let doc = unmasked.as_ref().unwrap_or(doc);
    let pixels = pictura_render::composite_region(doc, rect);
    let pixels = pictura_codec::buffer_to_srgb(doc, &pixels);
    let count = pixels.pixel_count();
    let [red, green, blue, alpha] =
        std::array::from_fn(|channel| &pixels.data[channel * count..(channel + 1) * count]);
    let mut coverage = vec![0; count];
    selection.coverage().read_rect(rect, &mut coverage);
    for (i, sample) in coverage.iter_mut().enumerate() {
        let gray = (2126 * u32::from(red[i])
            + 7152 * u32::from(green[i])
            + 722 * u32::from(blue[i])
            + 5000)
            / 10000;
        let product = (255 - gray) * u32::from(alpha[i]) * u32::from(*sample);
        *sample = ((product + 32_512) / 65_025) as u8;
    }
    if coverage.iter().all(|&value| value == 0) {
        return Vec::new();
    }
    let brush = Brush {
        width: pixels.width,
        height: pixels.height,
        coverage,
        settings: ActionDescriptor {
            name: String::new(),
            class: ActionClass {
                name: String::new(),
                id: ActionKey::Code(*b"Brsh"),
            },
            items: Vec::new(),
        },
    };
    encode_native(&Library {
        kind: Kind::Brushes,
        entries: vec![Preset {
            name: name.into(),
            payload: Payload::Brush(brush),
            opaque: Vec::new(),
        }],
    })
    .unwrap_or_default()
}
