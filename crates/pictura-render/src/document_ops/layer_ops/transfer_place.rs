//! Where copies dropped into another document land (`ui/layers-panel`, "Drag
//! a layer into another document"): kept in place, moved with the pointer, or
//! centred, all copies by one offset.

use pictura_core::{Document, PsdRect};

use super::move_content::content_rect;
use super::paths::resolve_path;
use super::shape_layer::{is_shape_layer, map_shape_layer};
use crate::document_ops::crop::offset_layer;

/// How a drop places the copied nodes.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DropPlacement {
    /// At their source document positions (a Layers-panel drag).
    Keep,
    /// Moved by `(dx, dy)`: the pointer's travel from the grab to the drop.
    Offset(i32, i32),
    /// The union of their content centred on the destination canvas.
    Centre,
    /// Shift: [`DropPlacement::Keep`] when the source has the destination's
    /// pixel size, else [`DropPlacement::Centre`].
    CentreUnlessSameSize,
}

/// Move every node at `paths` (and everything inside a group) by one offset
/// chosen by `placement`; `source_size` is the source document's pixel size.
/// Locks do not hold a new copy in place. Returns the offset applied, `(0, 0)`
/// when nothing moves or the copies have no content to centre.
pub fn place_copies(
    doc: &mut Document,
    paths: &[String],
    placement: DropPlacement,
    source_size: (u32, u32),
) -> (i32, i32) {
    let (dx, dy) = match placement {
        DropPlacement::Keep => (0, 0),
        DropPlacement::Offset(dx, dy) => (dx, dy),
        DropPlacement::CentreUnlessSameSize if source_size == (doc.width, doc.height) => (0, 0),
        DropPlacement::Centre | DropPlacement::CentreUnlessSameSize => {
            let Some(bounds) = paths
                .iter()
                .filter_map(|path| node_bounds(doc, path))
                .reduce(PsdRect::union)
            else {
                return (0, 0);
            };
            (
                (doc.width as i32 - bounds.width()) / 2 - bounds.left,
                (doc.height as i32 - bounds.height()) / 2 - bounds.top,
            )
        }
    };
    if (dx, dy) == (0, 0) {
        return (0, 0);
    }
    for path in paths {
        translate_node(doc, path, dx, dy);
    }
    (dx, dy)
}

/// The box a node's visible content fills: a group's members together, a
/// shape's outline, a pixel layer's non-transparent pixels, else its rect.
fn node_bounds(doc: &Document, path: &str) -> Option<PsdRect> {
    let layer = resolve_path(doc, path)?;
    if layer.is_group() {
        return (0..layer.children().len())
            .filter_map(|i| node_bounds(doc, &format!("{path}/{i}")))
            .reduce(PsdRect::union);
    }
    if layer.is_type() {
        if let Some(ink) = crate::damage::type_ink_influence(doc, path) {
            return Some(ink);
        }
    }
    content_rect(doc, path).filter(|rect| !rect.is_empty())
}

fn translate_node(doc: &mut Document, path: &str, dx: i32, dy: i32) {
    let Some(layer) = resolve_path(doc, path) else {
        return;
    };
    let children = layer.is_group().then(|| layer.children().len());
    if is_shape_layer(layer) {
        let lock = layer.lock;
        set_lock(doc, path, pictura_core::LockFlags::default());
        let (fx, fy) = (f64::from(dx), f64::from(dy));
        map_shape_layer(doc, path, Some((fx, fy)), |x, y| Some((x + fx, y + fy)));
        set_lock(doc, path, lock);
        return;
    }
    if let Some(layer) = super::paths::resolve_path_mut(doc, path) {
        offset_layer(layer, dx, dy);
    }
    for i in 0..children.unwrap_or(0) {
        translate_node(doc, &format!("{path}/{i}"), dx, dy);
    }
}

fn set_lock(doc: &mut Document, path: &str, lock: pictura_core::LockFlags) {
    if let Some(layer) = super::paths::resolve_path_mut(doc, path) {
        layer.lock = lock;
    }
}
