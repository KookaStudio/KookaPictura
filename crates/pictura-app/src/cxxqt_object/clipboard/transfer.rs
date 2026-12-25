//! Copies dropped from one open document into another: a Layers-panel or
//! Move-tool layer drag and a Move-tool drag of selected pixels. A copy into
//! another color mode or bit depth converts first (`conform_for_transfer`), and
//! a Move-tool drop places the copies by its pointer (`place_copies`).

use super::*;

use super::imp::clip_selection;
use crate::cxxqt_object::edit::Edit;
use crate::cxxqt_object::state::PictureViewRust;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_core::{ColorMode, Document};

use ffi::DropPlacement;

fn placement(kind: DropPlacement, dx: i32, dy: i32) -> pictura_render::DropPlacement {
    match kind {
        DropPlacement::Offset => pictura_render::DropPlacement::Offset(dx, dy),
        DropPlacement::Centre => pictura_render::DropPlacement::Centre,
        DropPlacement::Shift => pictura_render::DropPlacement::CentreUnlessSameSize,
        _ => pictura_render::DropPlacement::Keep,
    }
}

/// The refusal key of a conversion the engine could not make.
const CONVERSION_REFUSED: &str = "conversion";

pub(super) fn copy_refusal(view: &PictureView, source: &PictureView) -> QString {
    let (Some(dst), Some(src)) = (
        view.rust().session.doc.as_ref(),
        source.rust().session.doc.as_ref(),
    ) else {
        return QString::default();
    };
    pictura_render::transfer_refusal(src, dst)
        .map_or_else(QString::default, |mode| QString::from(mode_key(mode)))
}

fn mode_key(mode: ColorMode) -> &'static str {
    match mode {
        ColorMode::Bitmap => "bitmap",
        ColorMode::Indexed => "indexed",
        ColorMode::Duotone => "duotone",
        ColorMode::Multichannel => "multichannel",
        ColorMode::Grayscale => "grayscale",
        ColorMode::Rgb => "rgb",
        ColorMode::Cmyk => "cmyk",
        ColorMode::Lab => "lab",
    }
}

/// The destination's working CMYK profile and conversion options, as
/// `Image > Mode` uses them.
fn conversion(
    rust: &PictureViewRust,
) -> (
    Option<pictura_codec::Profile>,
    pictura_codec::ConversionOptions,
) {
    (
        pictura_codec::Profile::from_icc(rust.colors.working_cmyk()).ok(),
        rust.colors.conversion_options(),
    )
}

/// The writable destination document, or `None` for a read-only view.
fn destination(view: &PictureView) -> Option<&Document> {
    let rust = view.rust();
    if rust.session.read_only() {
        return None;
    }
    rust.session.doc.as_ref()
}

#[allow(clippy::too_many_arguments)]
pub(super) fn copy_layers_from_document(
    mut view: Pin<&mut PictureView>,
    source: &PictureView,
    paths: &QStringList,
    dest_anchor: &QString,
    source_anchor: &QString,
    kind: DropPlacement,
    dx: i32,
    dy: i32,
    refused_mode: &mut QString,
) -> QStringList {
    let dest_anchor = dest_anchor.to_string();
    let source_anchor = source_anchor.to_string();
    let Some(src) = source.rust().session.doc.as_ref() else {
        return QStringList::default();
    };
    // Refuse before `edit`, so a drop that cannot copy does not settle a pending
    // composite or cancel a vector place on the destination.
    let resolved = {
        let Some(dst) = destination(&view) else {
            return QStringList::default();
        };
        if let Some(mode) = pictura_render::transfer_refusal(src, dst) {
            *refused_mode = QString::from(mode_key(mode));
            return QStringList::default();
        }
        let mut resolved: Vec<String> = Vec::new();
        for path in paths.iter().map(|path| path.to_string()) {
            if resolved.contains(&path) {
                continue;
            }
            if pictura_render::resolve_path(src, &path).is_some() {
                resolved.push(path);
            }
        }
        if resolved.is_empty() {
            return QStringList::default();
        }
        // The document's own order is the contract; the target may have been
        // written by a command, not the panel.
        let order: std::collections::HashMap<String, usize> = pictura_render::flatten_rows(src)
            .into_iter()
            .enumerate()
            .map(|(index, (path, _))| (path, index))
            .collect();
        resolved.sort_by_key(|path| order.get(path).copied().unwrap_or(usize::MAX));
        resolved
    };
    let converted = {
        let Some(dst) = destination(&view) else {
            return QStringList::default();
        };
        let (profile, options) = conversion(view.rust());
        match pictura_render::conform_for_transfer(src, &resolved, dst, profile.as_ref(), options) {
            Ok(converted) => converted,
            Err(_) => {
                *refused_mode = QString::from(CONVERSION_REFUSED);
                return QStringList::default();
            }
        }
    };
    // A 32-bit tone map merges the copies: keep the first source path of each
    // converted node, so the dragged layer still picks the active copy.
    let mut sources: Vec<(String, String)> = Vec::new();
    for (original, path) in resolved.iter().zip(&converted.paths) {
        if !sources.iter().any(|(_, seen)| seen == path) {
            sources.push((original.clone(), path.clone()));
        }
    }
    let placement = placement(kind, dx, dy);
    let source_size = (src.width, src.height);
    let mut created: Vec<String> = Vec::new();
    view.as_mut().edit("Duplicate Layer", |rust| {
        let Some(dst) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        // A stale anchor takes `insert_node`'s root-append fallback, so compute
        // the insertion point for that case too.
        let anchor = if dest_anchor.is_empty()
            || pictura_render::resolve_path(dst, &dest_anchor).is_some()
        {
            dest_anchor.as_str()
        } else {
            ""
        };
        // A group or an empty target takes an append, which lands on top; a
        // sibling takes an insert above it. The insertion point is fixed for the
        // whole batch, so the source order is recovered by processing the
        // append case bottom-to-top and the sibling case top-to-bottom.
        let append = anchor.is_empty()
            || pictura_render::resolve_path(dst, anchor).is_some_and(|layer| layer.is_group());
        let (container, base) = if anchor.is_empty() {
            (String::new(), dst.layers.len())
        } else if append {
            let base =
                pictura_render::resolve_path(dst, anchor).map_or(0, |group| group.children().len());
            (anchor.to_string(), base)
        } else if let Some((parent, index)) = anchor.rsplit_once('/') {
            (parent.to_string(), index.parse::<usize>().unwrap_or(0) + 1)
        } else {
            (String::new(), anchor.parse::<usize>().unwrap_or(0) + 1)
        };
        let ordered: Vec<&(String, String)> = if append {
            sources.iter().rev().collect()
        } else {
            sources.iter().collect()
        };
        let mut inserted: Vec<String> = Vec::new();
        for (original, path) in ordered {
            if pictura_render::copy_path_to_document(&converted.doc, path, dst, anchor).is_some() {
                inserted.push(original.clone());
            }
        }
        if inserted.is_empty() {
            return Edit::None;
        }
        // Every copy lands at the same point, so the final index of the i-th
        // insertion is base + i for an append and base + (n - 1 - i) above a
        // sibling (later inserts push the earlier block up).
        let count = inserted.len();
        let mut pairs: Vec<(String, String)> = inserted
            .into_iter()
            .enumerate()
            .map(|(i, source)| {
                let index = if append {
                    base + i
                } else {
                    base + (count - 1 - i)
                };
                let path = if container.is_empty() {
                    index.to_string()
                } else {
                    format!("{container}/{index}")
                };
                (source, path)
            })
            .collect();
        if append {
            pairs.reverse();
        }
        let finals: Vec<String> = pairs.iter().map(|(_, path)| path.clone()).collect();
        pictura_render::place_copies(dst, &finals, placement, source_size);
        let active = pairs
            .iter()
            .find(|(source, _)| *source == source_anchor)
            .map(|(_, path)| path.clone())
            .unwrap_or_else(|| finals.first().cloned().unwrap_or_default());
        let mut target = rust.layer_target.clone();
        target.select(finals.clone(), Some(active), rust.session.doc.as_ref());
        rust.set_layer_target(target);
        created = finals;
        Edit::Structural { damage: None }
    });
    created.into_iter().map(QString::from).collect()
}

pub(super) fn copy_selection_from_document(
    mut view: Pin<&mut PictureView>,
    source: &PictureView,
    dest_anchor: &QString,
    kind: DropPlacement,
    dx: i32,
    dy: i32,
    refused_mode: &mut QString,
) -> QString {
    let dest_anchor = dest_anchor.to_string();
    let source_rust = source.rust();
    let (Some(src), Some(path), Some(coverage)) = (
        source_rust.session.doc.as_ref(),
        source_rust.layer_target.single(),
        clip_selection(source_rust),
    ) else {
        return QString::default();
    };
    let Some(pixels) = pictura_render::selection_transfer_source(src, path, &coverage) else {
        return QString::default();
    };
    let converted = {
        let Some(dst) = destination(&view) else {
            return QString::default();
        };
        if let Some(mode) = pictura_render::transfer_refusal(&pixels, dst) {
            *refused_mode = QString::from(mode_key(mode));
            return QString::default();
        }
        let (profile, options) = conversion(view.rust());
        let only = ["0".to_string()];
        match pictura_render::conform_for_transfer(&pixels, &only, dst, profile.as_ref(), options) {
            Ok(converted) => converted,
            Err(_) => {
                *refused_mode = QString::from(CONVERSION_REFUSED);
                return QString::default();
            }
        }
    };
    let placement = placement(kind, dx, dy);
    let source_size = (src.width, src.height);
    let mut created = String::new();
    view.as_mut().edit("Duplicate Layer", |rust| {
        let Some(dst) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        let name = pictura_render::next_layer_name(dst, "Layer");
        let anchor = if pictura_render::resolve_path(dst, &dest_anchor).is_some() {
            dest_anchor.as_str()
        } else {
            ""
        };
        let Some(path) =
            pictura_render::copy_path_to_document(&converted.doc, &converted.paths[0], dst, anchor)
        else {
            return Edit::None;
        };
        if let Some(layer) = pictura_render::resolve_path_mut(dst, &path) {
            layer.name = name;
        }
        pictura_render::place_copies(dst, std::slice::from_ref(&path), placement, source_size);
        rust.select_only_layer(&path);
        created = path;
        Edit::Structural { damage: None }
    });
    QString::from(created.as_str())
}
