//! The Advanced workspace beyond strokes: mesh files, mask sources, guides,
//! the live Reconstruct prompt, and Liquify under Quick Mask mode.

use super::*;

use pictura_core::{layer_pixel_locked, GuideOrientation};
use pictura_filters::{FreezeCombine, LiquifyMeshFileError};

use crate::cxxqt_object::filter_tools::{depth_gate, lens_blur_depths};
use crate::cxxqt_object::helpers::safe_io;
use crate::cxxqt_object::hit_testing::active_mask_target;
use crate::cxxqt_object::state::PictureViewRust;

/// Whether Liquify edits the active layer although Quick Mask mode is on.
/// Other filters edit the mask there; Liquify offers the mask as a freeze
/// source, so it needs the layer.
pub(in crate::cxxqt_object) fn quick_mask_layer_target(rust: &PictureViewRust) -> bool {
    if !rust.session.quick_mask.active || active_mask_target(rust).is_some() {
        return false;
    }
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    active_pixel_layer(doc, rust.layer_target.single()).is_some_and(|layer| {
        layer.visible && !layer_pixel_locked(layer) && layer.smart_object().is_none()
    }) && depth_gate::layer_native_refusal(rust).is_none()
}

/// Mask Options' sources, in menu order.
const SELECTION: i32 = 0;
const LAYER_MASK: i32 = 1;
const TRANSPARENCY: i32 = 2;
const QUICK_MASK: i32 = 3;

/// `source` over the active layer's rectangle, 255 frozen; `None` when the
/// document does not have it.
fn source_coverage(rust: &PictureViewRust, source: i32) -> Option<Vec<u8>> {
    if !source_available(rust, source) {
        return None;
    }
    match source {
        SELECTION => lens_blur_depths::source_plane(rust, lens_blur_depths::SELECTION),
        LAYER_MASK => lens_blur_depths::source_plane(rust, lens_blur_depths::LAYER_MASK),
        TRANSPARENCY => lens_blur_depths::source_plane(rust, lens_blur_depths::TRANSPARENCY),
        _ => {
            let doc = rust.session.doc.as_ref()?;
            let layer = active_pixel_layer(doc, rust.layer_target.single())?;
            let mask = rust.session.quick_mask.coverage.as_ref()?;
            Some(lens_blur_depths::selection_plane(mask, layer.rect))
        }
    }
}

fn source_available(rust: &PictureViewRust, source: i32) -> bool {
    let layer = rust
        .session
        .doc
        .as_ref()
        .and_then(|doc| active_pixel_layer(doc, rust.layer_target.single()));
    match source {
        SELECTION => rust.session.selection.is_some(),
        LAYER_MASK => layer.is_some_and(|l| l.mask.is_some()),
        TRANSPARENCY => layer.is_some_and(|l| l.channels().iter().any(|c| c.id == -1)),
        QUICK_MASK => rust.session.quick_mask.active && rust.session.quick_mask.coverage.is_some(),
        _ => false,
    }
}

pub(in crate::cxxqt_object) fn liquify_mask_source_available(
    view: &PictureView,
    source: i32,
) -> bool {
    source_available(view.rust(), source)
}

pub(in crate::cxxqt_object) fn liquify_mask_from(
    view: &PictureView,
    source: i32,
    combine: i32,
) -> bool {
    let how = match combine {
        0 => FreezeCombine::Replace,
        1 => FreezeCombine::Add,
        2 => FreezeCombine::Subtract,
        3 => FreezeCombine::Intersect,
        4 => FreezeCombine::Invert,
        _ => return false,
    };
    let Some(coverage) = source_coverage(view.rust(), source) else {
        return false;
    };
    with_session(false, |s| {
        let mut done = false;
        edit_mesh(s, |mesh| done = mesh.combine_freeze(&coverage, how));
        done
    })
}

pub(in crate::cxxqt_object) fn liquify_guides(view: &PictureView) -> Vec<f64> {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    let Some(layer) = active_pixel_layer(doc, rust.layer_target.single()) else {
        return Vec::new();
    };
    doc.guides
        .iter()
        .flat_map(|g| {
            let vertical = g.orientation == GuideOrientation::Vertical;
            let start = if vertical {
                layer.rect.left
            } else {
                layer.rect.top
            };
            [f64::from(u8::from(vertical)), g.position - f64::from(start)]
        })
        .collect()
}

pub(in crate::cxxqt_object) fn liquify_save_mesh(path: &QString) -> bool {
    let Some(mesh) = with_session(None, |s| Some(s.mesh.clone())) else {
        return false;
    };
    safe_io::write_atomically_with(&path.to_string(), false, |out| mesh.write_file(out)).is_ok()
}

pub(in crate::cxxqt_object) fn liquify_open_mesh(path: &QString) -> i32 {
    let loaded = std::fs::File::open(path.to_string())
        .and_then(|file| Ok((file.metadata()?, file)))
        .map_err(LiquifyMeshFileError::Io)
        .and_then(|(meta, file)| LiquifyMesh::read_file(file, meta.len()));
    match loaded {
        Ok(mesh) if with_session(false, |s| install_mesh(s, &mesh, true)) => 0,
        Ok(_) | Err(LiquifyMeshFileError::Io(_)) => 1,
        Err(LiquifyMeshFileError::NotAMesh) => 2,
        Err(LiquifyMeshFileError::NewerVersion) => 3,
        Err(LiquifyMeshFileError::Damaged) => 4,
    }
}

pub(in crate::cxxqt_object) fn liquify_reconstruct_preview(amount: f64) {
    with_session((), |s| {
        s.stroke_base = None;
        // Every amount starts from the mesh the prompt opened on.
        let base = s.reconstruct_base.take().unwrap_or_else(|| s.mesh.clone());
        s.mesh = base.clone();
        s.mesh.reconstruct(amount);
        s.reconstruct_base = Some(base);
    });
}

pub(in crate::cxxqt_object) fn liquify_reconstruct_finish(keep: bool) {
    with_session((), |s| {
        if let Some(base) = s.reconstruct_base.take() {
            if keep {
                record_change(s, base);
            } else {
                s.mesh = base;
            }
        }
    });
}
