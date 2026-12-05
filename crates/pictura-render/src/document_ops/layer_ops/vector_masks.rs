//! Layer > Vector Mask authoring: create (Reveal All / Hide All / Current Path),
//! delete, enable/disable, link/unlink, and rasterize to a layer mask. The
//! compositor already honours [`pictura_core::VectorMask`]; these edit the
//! layer's preserved `vmsk`/`vsms` block, which stays the source of truth.

use pictura_core::path::{PathPoint, Subpath};
use pictura_core::{Document, Layer, LayerBlock, LayerMask, PsdRect, VectorFillRule, VectorMask};

use super::paths::{resolve_path, resolve_path_mut};

/// The `vmsk` additional-layer-information key.
const VMSK: &[u8; 4] = b"vmsk";
/// The alternate vector-mask key some Photoshop shape layers use.
const VSMS: &[u8; 4] = b"vsms";

/// The vector mask kind [`add_vector_mask`] creates.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum VectorMaskKind<'a> {
    RevealAll,
    HideAll,
    /// Layer ▸ Vector Mask ▸ Current Path: the outline of the Paths panel's
    /// selected path, which the caller resolves.
    Path(&'a [Subpath]),
}

/// PSD `vmsk` flag word bits (Adobe PSD spec, one-indexed): bit 1 invert, bit 2
/// not-link, bit 3 disable. Decoded by `pictura_codec::decode_vector_mask`.
pub const VECTOR_MASK_FLAG_INVERT: u32 = 0x01;
pub const VECTOR_MASK_FLAG_NOT_LINKED: u32 = 0x02;
pub const VECTOR_MASK_FLAG_DISABLED: u32 = 0x04;

/// The flags word of an encoded `vmsk` block (bytes `4..8`), or 0 when absent.
pub(crate) fn flags_of(data: &[u8]) -> u32 {
    if data.len() < 8 {
        return 0;
    }
    u32::from_be_bytes([data[4], data[5], data[6], data[7]])
}

/// Overwrite an encoded `vmsk` block's flags word.
pub(crate) fn write_flags(data: &mut [u8], flags: u32) {
    if data.len() >= 8 {
        data[4..8].copy_from_slice(&flags.to_be_bytes());
    }
}

/// The layer's effective vector-mask key: `vmsk` when present, else `vsms`.
pub(crate) fn effective_key(layer: &Layer) -> Option<&'static [u8; 4]> {
    if layer.extra_block(VMSK).is_some() {
        Some(VMSK)
    } else if layer.extra_block(VSMS).is_some() {
        Some(VSMS)
    } else {
        None
    }
}

/// The layer's vector-mask outline as editable subpaths (document pixels), for
/// any layer kind; `None` without a mask or when its block is malformed.
pub fn vector_mask_paths(layer: &Layer, width: u32, height: u32) -> Option<Vec<Subpath>> {
    let key = effective_key(layer)?;
    pictura_codec::decode_vector_mask_paths(&layer.extra_block(key)?.data, width, height)
}

/// Editable contours only when the ordinary encoder can reproduce the mask
/// records without discarding unsupported information. Does not compare flags.
pub fn editable_vector_mask_paths(
    layer: &Layer,
    width: u32,
    height: u32,
) -> Option<(Vec<Subpath>, VectorFillRule)> {
    let mask = layer.vector_mask.as_ref()?;
    let rule = mask.subpaths.first()?.fill_rule;
    if mask.subpaths.iter().any(|path| path.fill_rule != rule) {
        return None;
    }
    let block = layer.extra_block(effective_key(layer)?)?;
    let paths = pictura_codec::decode_vector_mask_paths(&block.data, width, height)?;
    let canonical = pictura_codec::encode_vector_mask_with_rule(&paths, width, height, rule);
    (block.data.get(8..) == canonical.get(8..)).then_some((paths, rule))
}

/// Replace (`Some`) or remove (`None`) the layer's `key` block.
fn set_vector_mask_block(layer: &mut Layer, key: &[u8; 4], data: Option<Vec<u8>>) -> bool {
    let slot = layer.extra_blocks().iter().position(|b| &b.key == key);
    match (slot, data) {
        (Some(i), Some(data)) => {
            pictura_codec::edit_layer(layer, |parts| {
                parts.extra_blocks[i].data = data.into();
            });
            true
        }
        (None, Some(data)) => {
            pictura_codec::edit_layer(layer, |parts| {
                parts.extra_blocks.push(LayerBlock {
                    key: *key,
                    data: data.into(),
                })
            });
            true
        }
        (Some(i), None) => {
            pictura_codec::edit_layer(layer, |parts| parts.extra_blocks.remove(i));
            true
        }
        (None, None) => false,
    }
}

/// Remove every vector-mask block, so no key restores the mask on reload.
fn remove_vector_mask_blocks(layer: &mut Layer) {
    pictura_codec::edit_layer(layer, |parts| {
        parts
            .extra_blocks
            .retain(|block| &block.key != VMSK && &block.key != VSMS)
    });
}

/// Set or clear one flags bit in the effective vector-mask block and re-decode the
/// view from it, preserving the encoded path bytes exactly. Returns whether the
/// bit changed.
fn patch_flag(layer: &mut Layer, bit: u32, on: bool, width: u32, height: u32) -> bool {
    let Some(key) = effective_key(layer) else {
        return false;
    };
    let Some(index) = layer.extra_blocks().iter().position(|b| &b.key == key) else {
        return false;
    };
    let flags = flags_of(&layer.extra_blocks()[index].data);
    let updated = if on { flags | bit } else { flags & !bit };
    if updated == flags {
        return false;
    }
    pictura_codec::edit_layer(layer, |parts| {
        let data = &mut parts.extra_blocks[index].data;
        write_flags(data, updated);
        let view = pictura_codec::decode_vector_mask(data, width, height);
        parts.vector_mask = keep_params(parts.vector_mask.as_ref(), view);
    });
    true
}

/// `view` re-decoded from the effective `vmsk`/`vsms` bytes, carrying `old`'s
/// density and feather: they live in the layer's mask record, not in the block.
pub(crate) fn keep_params(
    old: Option<&VectorMask>,
    view: Option<VectorMask>,
) -> Option<VectorMask> {
    let mut view = view?;
    if let Some(old) = old {
        view.density = old.density;
        view.feather_bits = old.feather_bits;
    }
    Some(view)
}

/// Re-encode a layer's in-memory `VectorMask` view into its effective
/// `vmsk`/`vsms` block, preserving the block's flags (invert / disabled / link).
/// An external geometry operation such as rotation mutates the view directly,
/// so this keeps the authoritative raw block from going stale on save. Returns
/// false without a view. `ponytail:` re-encodes the flattened polyline, so a
/// rotated curved mask serializes as its flattened vertices — the compositor
/// already renders that polyline, so the result stays consistent.
pub fn sync_vector_mask_block(layer: &mut Layer, width: u32, height: u32) -> bool {
    let Some(view) = layer.vector_mask.as_ref() else {
        return false;
    };
    let subpaths = view.subpaths.clone();
    let mut view_flags = 0u32;
    if view.invert {
        view_flags |= VECTOR_MASK_FLAG_INVERT;
    }
    if view.disabled {
        view_flags |= VECTOR_MASK_FLAG_DISABLED;
    }
    let key = effective_key(layer).unwrap_or(VMSK);
    let flags = layer
        .extra_blocks()
        .iter()
        .find(|b| &b.key == key)
        .map(|b| flags_of(&b.data))
        .unwrap_or(view_flags);
    let mut data = pictura_codec::encode_vector_mask_view(&subpaths, width, height);
    write_flags(&mut data, flags);
    set_vector_mask_block(layer, key, Some(data))
}

/// A closed rectangle subpath over `rect`, in document pixels.
fn rect_subpath(rect: PsdRect) -> Subpath {
    let corner = |x: i32, y: i32| PathPoint {
        anchor: (x as f64, y as f64),
        in_handle: None,
        out_handle: None,
        smooth: false,
    };
    Subpath {
        operation: Default::default(),
        points: vec![
            corner(rect.left, rect.top),
            corner(rect.right, rect.top),
            corner(rect.right, rect.bottom),
            corner(rect.left, rect.bottom),
        ],
        closed: true,
    }
}

/// Add a vector mask to the layer at `path`. Reveal All authors a full-content
/// rectangle; Hide All authors the same rectangle with the invert flag; `Path`
/// authors the given outline. Does nothing and returns false when the layer
/// already has a vector mask, the path does not resolve, or the outline is
/// empty.
pub fn add_vector_mask(doc: &mut Document, path: &str, kind: VectorMaskKind) -> bool {
    let (width, height) = (doc.width, doc.height);
    let (subpaths, flags) = match kind {
        VectorMaskKind::Path(subpaths) => (subpaths.to_vec(), 0),
        VectorMaskKind::RevealAll | VectorMaskKind::HideAll => {
            let Some(layer) = resolve_path(doc, path) else {
                return false;
            };
            if layer.vector_mask.is_some() {
                return false;
            }
            let invert = matches!(kind, VectorMaskKind::HideAll);
            let flags = if invert { VECTOR_MASK_FLAG_INVERT } else { 0 };
            (vec![rect_subpath(layer.rect)], flags)
        }
    };
    if subpaths.is_empty() {
        return false;
    }
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    if layer.vector_mask.is_some() {
        return false;
    }
    let mut data = pictura_codec::encode_vector_mask(&subpaths, width, height);
    write_flags(&mut data, flags);
    layer.vector_mask = pictura_codec::decode_vector_mask(&data, width, height);
    set_vector_mask_block(layer, VMSK, Some(data));
    true
}

/// Remove the vector mask at `path`, reporting whether one existed.
pub fn delete_vector_mask(doc: &mut Document, path: &str) -> bool {
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    if layer.vector_mask.take().is_none() {
        return false;
    }
    remove_vector_mask_blocks(layer);
    true
}

/// Set the vector mask's enabled state (`enabled == false` sets its disabled
/// bit). Returns false when there is no mask or the state did not change.
pub fn set_vector_mask_enabled(doc: &mut Document, path: &str, enabled: bool) -> bool {
    let (width, height) = (doc.width, doc.height);
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    let Some(mask) = layer.vector_mask.as_ref() else {
        return false;
    };
    let disabled = !enabled;
    if mask.disabled == disabled {
        return false;
    }
    patch_flag(layer, VECTOR_MASK_FLAG_DISABLED, disabled, width, height)
}

/// Set the vector mask's linked state. The PSD "not linked" bit is only set or
/// cleared; every other flag bit and the path bytes are preserved. Returns
/// false without a mask or with no change.
pub fn set_vector_mask_linked(doc: &mut Document, path: &str, linked: bool) -> bool {
    let (width, height) = (doc.width, doc.height);
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    if layer.vector_mask.is_none() {
        return false;
    }
    patch_flag(layer, VECTOR_MASK_FLAG_NOT_LINKED, !linked, width, height)
}

/// Convert the layer's vector mask into a raster layer mask and drop the vector
/// mask. The new mask is the product of the vector coverage and any existing
/// layer mask's coverage over the layer's content rectangle, so the composite
/// is unchanged. Returns false without a vector mask.
pub fn rasterize_vector_mask(doc: &mut Document, path: &str) -> bool {
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    let Some(vector) = layer.vector_mask.take() else {
        return false;
    };
    remove_vector_mask_blocks(layer);
    let rect = layer.rect;
    let width = rect.width().max(0) as usize;
    let height = rect.height().max(0) as usize;
    if width == 0 || height == 0 {
        return true;
    }
    let existing = layer.mask.take();
    let mut data = vec![255u8; width * height];
    for row in 0..height {
        for col in 0..width {
            let x = rect.left + col as i32;
            let y = rect.top + row as i32;
            let vector = u32::from(crate::mask_refine::vector(Some(&vector), rect, x, y));
            let raster = existing.as_ref().map_or(255, |mask| {
                u32::from(crate::mask_refine::raster(mask, rect, x, y))
            });
            data[row * width + col] = ((vector * raster + 127) / 255) as u8;
        }
    }
    layer.mask = Some(LayerMask {
        rect,
        default_color: 255,
        disabled: false,
        flags: 0,
        data: Some(data.into()),
        ..Default::default()
    });
    true
}

/// Set the vector mask's density (PSD 0-255; 255 is the path as drawn).
/// Returns false without a vector mask or with no change.
pub fn set_vector_mask_density(doc: &mut Document, path: &str, density: u8) -> bool {
    let Some(mask) = resolve_path_mut(doc, path).and_then(|layer| layer.vector_mask.as_mut())
    else {
        return false;
    };
    if mask.density == density {
        return false;
    }
    mask.density = density;
    true
}

/// Set the vector mask's feather radius in pixels. Returns false without a
/// vector mask, for a negative or non-finite radius, or with no change.
pub fn set_vector_mask_feather(doc: &mut Document, path: &str, radius: f64) -> bool {
    if !radius.is_finite() || radius < 0.0 {
        return false;
    }
    let Some(mask) = resolve_path_mut(doc, path).and_then(|layer| layer.vector_mask.as_mut())
    else {
        return false;
    };
    if mask.feather() == radius {
        return false;
    }
    mask.set_feather(radius);
    true
}

/// The vector mask's density (0-255) and feather radius in pixels; `None`
/// without a vector mask.
pub fn vector_mask_refinement(doc: &Document, path: &str) -> Option<(u8, f64)> {
    let mask = resolve_path(doc, path)?.vector_mask.as_ref()?;
    Some((mask.density, mask.feather()))
}

/// Whether the layer at `path` has a vector mask.
pub fn has_vector_mask(doc: &Document, path: &str) -> bool {
    resolve_path(doc, path).is_some_and(|layer| layer.vector_mask.is_some())
}

/// Whether the layer at `path`'s vector mask is linked. A new mask is linked.
pub fn vector_mask_linked(doc: &Document, path: &str) -> bool {
    resolve_path(doc, path)
        .and_then(|layer| effective_key(layer).and_then(|key| layer.extra_block(key)))
        .is_some_and(|block| flags_of(&block.data) & VECTOR_MASK_FLAG_NOT_LINKED == 0)
}

/// Whether the layer at `path`'s vector mask is disabled (its pixels ignored).
pub fn vector_mask_disabled(doc: &Document, path: &str) -> bool {
    resolve_path(doc, path)
        .and_then(|layer| layer.vector_mask.as_ref())
        .is_some_and(|mask| mask.disabled)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::composite_rgba;
    use pictura_core::PixelBuffer;

    fn doc(width: u32, height: u32) -> Document {
        let rgba = vec![255u8; (width * height * 4) as usize];
        Document::from_rgba("L", width, height, &rgba)
    }

    fn alpha(buf: &PixelBuffer, x: u32, y: u32) -> u8 {
        let plane = (buf.width * buf.height) as usize;
        buf.data[3 * plane + (y * buf.width + x) as usize]
    }

    #[test]
    fn add_reveal_all_authors_a_rect_and_refuses_a_second() {
        let mut doc = doc(4, 4);
        let plain = composite_rgba(&doc).data;
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::RevealAll));
        assert!(has_vector_mask(&doc, "0"));
        assert!(vector_mask_linked(&doc, "0"), "a new mask is linked");
        assert!(!vector_mask_disabled(&doc, "0"));
        assert_eq!(composite_rgba(&doc).data, plain, "reveal all is a no-op");
        assert!(!add_vector_mask(&mut doc, "0", VectorMaskKind::RevealAll));
        assert!(!add_vector_mask(&mut doc, "9", VectorMaskKind::RevealAll));
    }

    #[test]
    fn rasterized_vector_mask_is_linked() {
        let mut doc = doc(4, 4);
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::RevealAll));
        assert!(rasterize_vector_mask(&mut doc, "0"));
        assert!(crate::layer_mask_linked(&doc, "0"));
        assert_eq!(doc.layers[0].mask.as_ref().unwrap().flags & 1, 0);
    }

    #[test]
    fn density_and_feather_survive_a_flag_change_and_rasterize() {
        let mut doc = doc(4, 4);
        assert!(!set_vector_mask_density(&mut doc, "0", 128), "no mask");
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::HideAll));
        assert!(set_vector_mask_density(&mut doc, "0", 128));
        assert!(!set_vector_mask_density(&mut doc, "0", 128), "unchanged");
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 127);
        assert!(!set_vector_mask_feather(&mut doc, "0", -2.0));
        assert!(set_vector_mask_feather(&mut doc, "0", 1.5));
        assert!(set_vector_mask_linked(&mut doc, "0", false));
        assert_eq!(
            vector_mask_refinement(&doc, "0"),
            Some((128, 1.5)),
            "a re-decoded view keeps the record's parameters"
        );
        let shown = composite_rgba(&doc).data;
        assert!(rasterize_vector_mask(&mut doc, "0"));
        assert_eq!(composite_rgba(&doc).data, shown, "rasterize bakes them");
        assert_eq!(vector_mask_refinement(&doc, "0"), None);
    }

    #[test]
    fn hide_all_hides_the_composite_and_delete_restores_it() {
        let mut doc = doc(4, 4);
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::HideAll));
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 0);
        assert!(delete_vector_mask(&mut doc, "0"));
        assert!(!has_vector_mask(&doc, "0"));
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 255);
        assert!(!delete_vector_mask(&mut doc, "0"), "no mask left");
    }

    #[test]
    fn path_kind_authors_the_given_subpaths() {
        let mut doc = doc(4, 4);
        assert!(!add_vector_mask(&mut doc, "0", VectorMaskKind::Path(&[])));
        let corner = |x: f64, y: f64| PathPoint {
            anchor: (x, y),
            in_handle: None,
            out_handle: None,
            smooth: false,
        };
        let square = [Subpath {
            operation: Default::default(),
            points: vec![
                corner(1.0, 1.0),
                corner(3.0, 1.0),
                corner(3.0, 3.0),
                corner(1.0, 3.0),
            ],
            closed: true,
        }];
        assert!(add_vector_mask(
            &mut doc,
            "0",
            VectorMaskKind::Path(&square)
        ));
        assert!(has_vector_mask(&doc, "0"));
        assert_eq!(
            vector_mask_paths(&doc.layers[0], 4, 4).as_deref(),
            Some(&square[..])
        );
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 0, "outside the path");
        assert_eq!(alpha(&composite_rgba(&doc), 2, 2), 255, "inside the path");
    }

    #[test]
    fn rewriting_the_outline_keeps_the_mask_flags() {
        let mut doc = doc(4, 4);
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::HideAll));
        assert!(set_vector_mask_enabled(&mut doc, "0", false));
        assert!(set_vector_mask_linked(&mut doc, "0", false));
        let mut outline = vector_mask_paths(&doc.layers[0], 4, 4).expect("outline");
        outline[0].points[0].anchor = (1.0, 1.0);
        crate::set_layer_shape_paths(&mut doc.layers[0], &outline, 4, 4);
        let flags = flags_of(&doc.layers[0].extra_block(VMSK).unwrap().data);
        assert_eq!(
            flags,
            VECTOR_MASK_FLAG_INVERT | VECTOR_MASK_FLAG_DISABLED | VECTOR_MASK_FLAG_NOT_LINKED
        );
        let view = doc.layers[0].vector_mask.as_ref().expect("view");
        assert!(view.invert && view.disabled);
        assert_eq!(vector_mask_paths(&doc.layers[0], 4, 4), Some(outline));
    }

    #[test]
    fn set_enabled_toggles_the_bit_and_preserves_the_path() {
        let mut doc = doc(4, 4);
        assert!(!set_vector_mask_enabled(&mut doc, "0", false));
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::HideAll));
        let path_before = doc.layers[0].extra_block(VMSK).unwrap().data[8..].to_vec();
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 0);
        assert!(set_vector_mask_enabled(&mut doc, "0", false));
        assert!(vector_mask_disabled(&doc, "0"));
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 255);
        let path_after = doc.layers[0].extra_block(VMSK).unwrap().data[8..].to_vec();
        assert_eq!(path_before, path_after, "the path bytes are untouched");
        assert!(!set_vector_mask_enabled(&mut doc, "0", false), "no change");
        assert!(set_vector_mask_enabled(&mut doc, "0", true));
        assert!(!vector_mask_disabled(&doc, "0"));
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 0);
    }

    #[test]
    fn set_linked_round_trips_and_preserves_other_bits() {
        let mut doc = doc(4, 4);
        assert!(!set_vector_mask_linked(&mut doc, "0", false));
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::RevealAll));
        assert!(vector_mask_linked(&doc, "0"));
        // Set an unrelated bit and the invert bit, then unlink.
        pictura_codec::edit_layer(&mut doc.layers[0], |parts| {
            let data = &mut parts.extra_blocks[0].data;
            let flags = flags_of(data) | VECTOR_MASK_FLAG_INVERT | 0x08;
            write_flags(data, flags);
        });
        assert!(set_vector_mask_linked(&mut doc, "0", false));
        let flags = flags_of(&doc.layers[0].extra_block(VMSK).unwrap().data);
        assert_eq!(
            flags,
            VECTOR_MASK_FLAG_INVERT | 0x08 | VECTOR_MASK_FLAG_NOT_LINKED
        );
        assert!(!vector_mask_linked(&doc, "0"));
        assert!(!set_vector_mask_linked(&mut doc, "0", false), "no change");
        assert!(set_vector_mask_linked(&mut doc, "0", true));
        assert!(vector_mask_linked(&doc, "0"));
    }

    #[test]
    fn reads_report_absence() {
        let doc = doc(4, 4);
        assert!(!has_vector_mask(&doc, "0"));
        assert!(!vector_mask_linked(&doc, "0"));
        assert!(!vector_mask_disabled(&doc, "0"));
        assert!(!has_vector_mask(&doc, "9"));
        assert!(!vector_mask_linked(&doc, "9"));
        assert!(!vector_mask_disabled(&doc, "9"));
    }

    #[test]
    fn rasterize_replaces_the_vector_mask_with_a_layer_mask() {
        let mut doc = doc(4, 4);
        assert!(!rasterize_vector_mask(&mut doc, "0"));
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::HideAll));
        let hidden = composite_rgba(&doc).data;
        assert!(rasterize_vector_mask(&mut doc, "0"));
        assert!(!has_vector_mask(&doc, "0"));
        assert!(doc.layers[0].mask.is_some());
        assert_eq!(
            composite_rgba(&doc).data,
            hidden,
            "the composite is unchanged"
        );
        assert!(!rasterize_vector_mask(&mut doc, "0"), "no vector mask left");
    }

    #[test]
    fn rasterize_multiplies_an_existing_layer_mask() {
        let mut doc = doc(4, 4);
        assert!(super::super::layer_masks::add_layer_mask(
            &mut doc,
            "0",
            super::super::layer_masks::LayerMaskKind::HideAll,
            None,
        ));
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::RevealAll));
        let before = composite_rgba(&doc).data;
        assert!(rasterize_vector_mask(&mut doc, "0"));
        assert!(doc.layers[0].mask.is_some());
        assert_eq!(composite_rgba(&doc).data, before);
    }

    #[test]
    fn a_disabled_vector_mask_rasterizes_permissively() {
        let mut doc = doc(4, 4);
        assert!(add_vector_mask(&mut doc, "0", VectorMaskKind::HideAll));
        assert!(set_vector_mask_enabled(&mut doc, "0", false));
        let shown = composite_rgba(&doc).data;
        assert!(rasterize_vector_mask(&mut doc, "0"));
        let mask = doc.layers[0].mask.as_ref().unwrap();
        assert_eq!(mask.data.as_deref(), Some(&[255u8; 16][..]));
        assert_eq!(composite_rgba(&doc).data, shown);
    }

    /// A 4x4 white layer with a `(1,1)-(3,3)` `vsms` mask view and block.
    fn vsms_doc() -> Document {
        let mut doc = doc(4, 4);
        let corner = |x: f64, y: f64| PathPoint {
            anchor: (x, y),
            in_handle: None,
            out_handle: None,
            smooth: false,
        };
        let data = pictura_codec::encode_vector_mask(
            &[Subpath {
                operation: Default::default(),
                points: vec![
                    corner(1.0, 1.0),
                    corner(3.0, 1.0),
                    corner(3.0, 3.0),
                    corner(1.0, 3.0),
                ],
                closed: true,
            }],
            4,
            4,
        );
        let layer = &mut doc.layers[0];
        layer.vector_mask = pictura_codec::decode_vector_mask(&data, 4, 4);
        pictura_codec::edit_layer(layer, |parts| {
            parts.extra_blocks.push(LayerBlock {
                key: *b"vsms",
                data: data.into(),
            })
        });
        doc
    }

    #[test]
    fn a_vsms_mask_deletes_and_round_trips() {
        let mut doc = vsms_doc();
        assert!(has_vector_mask(&doc, "0"));
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 0, "masked out");
        assert!(delete_vector_mask(&mut doc, "0"));
        assert!(!has_vector_mask(&doc, "0"));
        assert!(doc.layers[0].extra_block(b"vmsk").is_none());
        assert!(doc.layers[0].extra_block(b"vsms").is_none());
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 255, "mask removed");

        let bytes = pictura_codec::write_psd(&doc).expect("writes");
        let back = pictura_codec::read_psd(&bytes).expect("re-reads");
        assert!(
            back.layers[0].vector_mask.is_none(),
            "a deleted vsms mask must not return on reload"
        );
    }

    #[test]
    fn a_vsms_mask_flags_and_link_edit() {
        let mut doc = vsms_doc();
        assert!(vector_mask_linked(&doc, "0"));
        let path_before = doc.layers[0].extra_block(b"vsms").unwrap().data[8..].to_vec();

        assert!(set_vector_mask_linked(&mut doc, "0", false));
        assert!(!vector_mask_linked(&doc, "0"));
        let flags = flags_of(&doc.layers[0].extra_block(b"vsms").unwrap().data);
        assert_eq!(flags, VECTOR_MASK_FLAG_NOT_LINKED);

        assert!(set_vector_mask_enabled(&mut doc, "0", false));
        assert!(vector_mask_disabled(&doc, "0"));
        let flags = flags_of(&doc.layers[0].extra_block(b"vsms").unwrap().data);
        assert_eq!(
            flags,
            VECTOR_MASK_FLAG_NOT_LINKED | VECTOR_MASK_FLAG_DISABLED
        );
        assert_eq!(alpha(&composite_rgba(&doc), 0, 0), 255, "disabled mask");

        let path_after = doc.layers[0].extra_block(b"vsms").unwrap().data[8..].to_vec();
        assert_eq!(path_before, path_after, "the path bytes are untouched");

        assert!(set_vector_mask_enabled(&mut doc, "0", true));
        assert!(!vector_mask_disabled(&doc, "0"));
    }

    #[test]
    fn sync_rewrites_the_vsms_block_without_a_vmsk() {
        let mut doc = vsms_doc();
        let before = doc.layers[0]
            .extra_block(b"vsms")
            .expect("vsms block")
            .data
            .clone();
        doc.layers[0]
            .vector_mask
            .as_mut()
            .expect("vsms view")
            .subpaths[0]
            .points[0] = [512, 512];

        assert!(sync_vector_mask_block(&mut doc.layers[0], 4, 4));
        assert!(
            doc.layers[0].extra_block(b"vmsk").is_none(),
            "no vmsk authored"
        );
        let after = doc.layers[0].extra_block(b"vsms").expect("vsms rewritten");
        assert_ne!(after.data, before, "the vsms body changed");
        let decoded = pictura_codec::decode_vector_mask(&after.data, 4, 4).expect("decodes");
        assert_eq!(decoded.subpaths[0].points[0], [512, 512]);
    }

    #[test]
    fn a_vsms_mask_rasterizes_without_a_reload_change() {
        let mut doc = vsms_doc();
        let before = composite_rgba(&doc).data;
        assert!(rasterize_vector_mask(&mut doc, "0"));
        assert!(!has_vector_mask(&doc, "0"));
        assert!(doc.layers[0].extra_block(b"vmsk").is_none());
        assert!(doc.layers[0].extra_block(b"vsms").is_none());
        assert!(doc.layers[0].mask.is_some());
        assert_eq!(composite_rgba(&doc).data, before);

        let bytes = pictura_codec::write_psd(&doc).expect("writes");
        let back = pictura_codec::read_psd(&bytes).expect("re-reads");
        assert!(
            back.layers[0].vector_mask.is_none(),
            "rasterized vsms must not return on reload"
        );
        assert!(back.layers[0].mask.is_some());
        assert_eq!(composite_rgba(&back).data, before);
    }

    #[test]
    fn vsms_read_predicates_track_the_effective_block() {
        let mut doc = vsms_doc();
        assert!(has_vector_mask(&doc, "0"));
        assert!(vector_mask_linked(&doc, "0"));
        assert!(!vector_mask_disabled(&doc, "0"));

        pictura_codec::edit_layer(doc.layers[0].as_mut(), |parts| {
            parts.extra_blocks.push(LayerBlock {
                key: *b"vmsk",
                data: {
                    let mut data = pictura_codec::encode_vector_mask(&[], 4, 4);
                    write_flags(&mut data, VECTOR_MASK_FLAG_NOT_LINKED);
                    data.into()
                },
            })
        });
        assert!(
            !vector_mask_linked(&doc, "0"),
            "the linked read follows the effective vmsk block"
        );
    }
}
