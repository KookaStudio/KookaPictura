//! Decode a layer's preserved `vmsk`/`vsms` block into the derived
//! [`pictura_core::VectorMask`] view, and author one from a Work Path outline.
//!
//! The raw block stays in `Layer.extra_blocks()` and is the source of truth for
//! re-emission; this module only parses and flattens it. A malformed block
//! leaves the view unset rather than failing the document.

use pictura_core::path::{PathOperation, PathPoint, Subpath};
use pictura_core::{Layer, LayerStack, VectorFillRule, VectorMask, VectorSubpath};

use crate::common::Reader;

/// 8.24 fixed-point denominator: `0x01000000` maps to the document extent.
const FIXED_ONE: f64 = 0x0100_0000 as f64;
/// Every path record is a 2-byte selector plus a 24-byte payload.
const RECORD: usize = 26;
/// Cubics are flattened at a fixed subdivision; see `flatten`.
const SUBDIVISIONS: u32 = 16;

/// Resolve the layer vector mask for `layers` (and their children) against the
/// document size. `vmsk` is effective when present, even if malformed;
/// otherwise `vsms` is consulted. Never fails: an absent or unparseable
/// effective block leaves `vector_mask` unset.
pub(crate) fn resolve_vector_masks(layers: &mut LayerStack, width: u32, height: u32) {
    for layer in layers.iter_mut() {
        // A pixel mask rendered from a vector path keeps the source `vmsk`, but
        // Photoshop does not expose that path as a live vector mask. A `-3`
        // channel means a real raster+vector composite, so keep the view.
        let rendered_source = !layer.pixel_data_irrelevant
            && layer.mask.as_ref().is_some_and(|mask| {
                mask.flags & crate::mask_params::FLAG_USER_MASK_FROM_RENDER != 0
            })
            && !layer.raw_channels().iter().any(|channel| channel.id == -3);
        // The reader leaves the mask record's vector density and feather on a
        // placeholder view.
        // ponytail: a suppressed path's vector density/feather is normalized on
        // save; the model has no carrier for those inert fields.
        let params = layer.vector_mask.take();
        layer.vector_mask = if rendered_source {
            None
        } else {
            vector_mask_block(layer)
                .and_then(|block| decode(&block.data, width, height))
                .map(|mut view| {
                    if let Some(params) = params {
                        view.density = params.density;
                        view.feather_bits = params.feather_bits;
                    }
                    view
                })
        };
        if let Some(children) = layer.children_mut() {
            resolve_vector_masks(children, width, height);
        }
    }
}

/// The layer's effective vector-mask block: `vmsk` when present, else `vsms`.
fn vector_mask_block(layer: &Layer) -> Option<&pictura_core::LayerBlock> {
    layer
        .extra_block(b"vmsk")
        .or_else(|| layer.extra_block(b"vsms"))
}

/// Decode a `vmsk`/`vsms` block against the document size; `None` when malformed.
pub fn decode_vector_mask(data: &[u8], width: u32, height: u32) -> Option<VectorMask> {
    decode(data, width, height)
}

/// Decode a `vmsk`/`vsms` block's subpaths as editable Bezier anchors in
/// document pixels: a handle that sits on its anchor reads as absent, and a
/// linked knot is smooth. `None` when malformed.
pub fn decode_vector_mask_paths(data: &[u8], width: u32, height: u32) -> Option<Vec<Subpath>> {
    let mut r = Reader::new(data);
    if r.u32().ok()? != 3 {
        return None;
    }
    r.u32().ok()?;
    decode_path_records(data.get(8..)?, width, height)
}

/// Decode bare path records (a `vmsk` body, or a path image resource's data)
/// as editable subpaths in document pixels; `None` when malformed.
pub(crate) fn decode_path_records(data: &[u8], width: u32, height: u32) -> Option<Vec<Subpath>> {
    let mut r = Reader::new(data);
    let px = |raw: i32, extent: u32| raw as f64 / FIXED_ONE * extent as f64;
    let mut subpaths = Vec::new();
    let mut has_operations = false;
    while r.remaining() >= RECORD {
        match r.u16().ok()? {
            selector @ (0 | 3) => {
                let count = r.u16().ok()? as usize;
                let (raw, fill, index) = read_component(&mut r)?;
                has_operations |= explicit_component(raw, fill, index);
                let mut points = Vec::with_capacity(count);
                for _ in 0..count {
                    let kind = r.u16().ok()?;
                    if !matches!(kind, 1 | 2 | 4 | 5) {
                        return None;
                    }
                    let mut xy = [(0.0, 0.0); 3];
                    for slot in &mut xy {
                        let y = r.i32().ok()?;
                        let x = r.i32().ok()?;
                        *slot = (px(x, width), px(y, height));
                    }
                    let [preceding, anchor, leaving] = xy;
                    let handle = |h: (f64, f64)| {
                        ((h.0 - anchor.0).abs() > 1e-6 || (h.1 - anchor.1).abs() > 1e-6)
                            .then_some(h)
                    };
                    points.push(PathPoint {
                        anchor,
                        in_handle: handle(preceding),
                        out_handle: handle(leaving),
                        smooth: matches!(kind, 1 | 4),
                    });
                }
                subpaths.push(Subpath {
                    operation: decode_operation(raw),
                    points,
                    closed: selector == 0,
                });
            }
            1 | 2 | 4 | 5 => return None,
            6..=8 => r.skip(24).ok()?,
            _ => return None,
        }
    }
    if !has_operations {
        for subpath in &mut subpaths {
            subpath.operation = PathOperation::Shared;
        }
    }
    Some(subpaths)
}

/// Read the native operation, fill rule, and origination index.
fn read_component(r: &mut Reader<'_>) -> Option<(i16, u16, u32)> {
    let operation = r.i16().ok()?;
    let fill = r.u16().ok()?;
    r.skip(4).ok()?;
    let index = r.u32().ok()?;
    r.skip(10).ok()?;
    Some((operation, fill, index))
}

// Old app masks and path resources use index 0 and a shared fill. All-zero
// length records are also valid legacy paths, where 0 is not an explicit XOR.
fn explicit_component(operation: i16, fill: u16, index: u32) -> bool {
    index != 0
        || matches!(operation, -1 | 2 | 3)
        || operation == 0 && fill != 0
        || fill == 1 && operation == 1
}

fn decode_operation(operation: i16) -> PathOperation {
    match operation {
        -1 => PathOperation::Continue,
        0 => PathOperation::Exclude,
        2 => PathOperation::Subtract,
        3 => PathOperation::Intersect,
        _ => PathOperation::Combine,
    }
}

fn encode_operation(operation: PathOperation) -> i16 {
    match operation {
        PathOperation::Continue => -1,
        PathOperation::Exclude => 0,
        PathOperation::Shared | PathOperation::Combine => 1,
        PathOperation::Subtract => 2,
        PathOperation::Intersect => 3,
    }
}

#[derive(Default)]
struct ComponentIndex {
    index: u32,
    previous: Option<PathOperation>,
}

impl ComponentIndex {
    fn next(&mut self, operation: PathOperation) -> (i16, u32) {
        let start = operation.starts_component(self.previous);
        if start && self.previous.is_some() {
            self.index += 1;
        }
        let raw = if start && operation == PathOperation::Continue {
            1
        } else if start {
            encode_operation(operation)
        } else {
            -1
        };
        self.previous = Some(operation);
        (raw, self.index)
    }
}

fn write_component(out: &mut Vec<u8>, operation: i16, fill: u16, index: u32) {
    out.extend_from_slice(&operation.to_be_bytes());
    out.extend_from_slice(&fill.to_be_bytes());
    out.extend_from_slice(&[0u8; 4]);
    out.extend_from_slice(&index.to_be_bytes());
    out.extend_from_slice(&[0u8; 10]);
}

/// Author a version-3 `vmsk` block (no flags) holding `subpaths`: a leading
/// path-fill-rule record, then per subpath a length record and its knots,
/// linked where the point is smooth. Coordinates are
/// 8.24 fractions of the document extent, `(y, x)` as the format orders them.
pub fn encode_vector_mask(subpaths: &[Subpath], width: u32, height: u32) -> Vec<u8> {
    encode_vector_mask_with_rule(subpaths, width, height, VectorFillRule::EvenOdd)
}

/// Author a version-3 mask while retaining Bézier knots and the chosen fill rule.
pub fn encode_vector_mask_with_rule(
    subpaths: &[Subpath],
    width: u32,
    height: u32,
    rule: VectorFillRule,
) -> Vec<u8> {
    let mut out = Vec::with_capacity(8 + RECORD * (1 + subpaths.len() * 5));
    out.extend_from_slice(&3u32.to_be_bytes());
    out.extend_from_slice(&0u32.to_be_bytes());
    encode_path_records(subpaths, width, height, rule, &mut out);
    out
}

/// Append the bare path records `encode_vector_mask` frames: the fill-rule
/// record, then each subpath's length record and knots.
pub(crate) fn encode_path_records(
    subpaths: &[Subpath],
    width: u32,
    height: u32,
    rule: VectorFillRule,
    out: &mut Vec<u8>,
) {
    out.extend_from_slice(&6u16.to_be_bytes());
    out.extend_from_slice(&[0u8; 24]);
    let fixed = |v: f64, extent: u32| ((v / extent.max(1) as f64) * FIXED_ONE).round() as i32;
    let fill: u16 = match rule {
        VectorFillRule::EvenOdd => 0,
        VectorFillRule::NonZero => 2,
    };
    let explicit = subpaths
        .iter()
        .any(|path| path.operation != PathOperation::Shared);
    let mut components = ComponentIndex::default();
    for subpath in subpaths {
        let selector: u16 = if subpath.closed { 0 } else { 3 };
        out.extend_from_slice(&selector.to_be_bytes());
        out.extend_from_slice(&(subpath.points.len() as u16).to_be_bytes());
        let (operation, index) = if explicit {
            components.next(subpath.operation)
        } else {
            (1, 0)
        };
        write_component(
            out,
            operation,
            if explicit { fill.max(1) } else { fill },
            index,
        );
        let (linked, unlinked): (u16, u16) = if subpath.closed { (1, 2) } else { (4, 5) };
        for p in &subpath.points {
            let kind = if p.smooth { linked } else { unlinked };
            out.extend_from_slice(&kind.to_be_bytes());
            for (x, y) in [
                p.in_handle.unwrap_or(p.anchor),
                p.anchor,
                p.out_handle.unwrap_or(p.anchor),
            ] {
                out.extend_from_slice(&fixed(y, height).to_be_bytes());
                out.extend_from_slice(&fixed(x, width).to_be_bytes());
            }
        }
    }
}

/// Author a version-3 `vmsk` block from an already-flattened
/// [`VectorSubpath`] view, preserving each subpath's operation and fill rule.
/// The polyline vertices are written as corner knots; this is the inverse of
/// [`decode`] over the serializable fields, used when an in-session geometry
/// operation (e.g. rotation) mutates the view and the authoritative raw block
/// must be kept in sync.
pub fn encode_vector_mask_view(subpaths: &[VectorSubpath], width: u32, height: u32) -> Vec<u8> {
    let mut out = Vec::with_capacity(8 + RECORD * (1 + subpaths.len() * 5));
    out.extend_from_slice(&3u32.to_be_bytes());
    out.extend_from_slice(&0u32.to_be_bytes());
    out.extend_from_slice(&6u16.to_be_bytes());
    out.extend_from_slice(&[0u8; 24]);
    let fixed = |v: f64, extent: u32| ((v / extent.max(1) as f64) * FIXED_ONE).round() as i32;
    let explicit = subpaths
        .iter()
        .any(|path| path.path_operation != PathOperation::Shared);
    let mut components = ComponentIndex::default();
    for subpath in subpaths {
        let selector: u16 = if subpath.closed { 0 } else { 3 };
        out.extend_from_slice(&selector.to_be_bytes());
        out.extend_from_slice(&(subpath.points.len() as u16).to_be_bytes());
        let fill: u16 = match subpath.fill_rule {
            VectorFillRule::NonZero => 2,
            VectorFillRule::EvenOdd => 0,
        };
        let (operation, index) = if explicit {
            components.next(subpath.path_operation)
        } else {
            (subpath.operation, 0)
        };
        write_component(
            &mut out,
            operation,
            if explicit { fill.max(1) } else { fill },
            index,
        );
        let knot: u16 = if subpath.closed { 2 } else { 5 };
        for p in &subpath.points {
            out.extend_from_slice(&knot.to_be_bytes());
            let y = fixed(p[1] as f64 / 256.0, height);
            let x = fixed(p[0] as f64 / 256.0, width);
            for _ in 0..3 {
                out.extend_from_slice(&y.to_be_bytes());
                out.extend_from_slice(&x.to_be_bytes());
            }
        }
    }
    out
}

/// One knot in 1/256-pixel document coordinates.
struct Knot {
    preceding: [i32; 2],
    anchor: [i32; 2],
    leaving: [i32; 2],
}

fn decode(data: &[u8], width: u32, height: u32) -> Option<VectorMask> {
    let mut r = Reader::new(data);
    if r.u32().ok()? != 3 {
        return None;
    }
    let flags = r.u32().ok()?;
    let mut mask = VectorMask {
        subpaths: Vec::new(),
        invert: flags & 0x01 != 0,
        disabled: flags & 0x04 != 0,
        ..Default::default()
    };
    let mut has_operations = false;
    while r.remaining() >= RECORD {
        let selector = r.u16().ok()?;
        match selector {
            0 | 3 => {
                let closed = selector == 0;
                let count = r.u16().ok()? as usize;
                let (operation, fill, index) = read_component(&mut r)?;
                has_operations |= explicit_component(operation, fill, index);
                let mut knots = Vec::with_capacity(count);
                for _ in 0..count {
                    if r.remaining() < RECORD {
                        return None;
                    }
                    if !matches!(r.u16().ok()?, 1 | 2 | 4 | 5) {
                        return None;
                    }
                    knots.push(read_knot(&mut r, width, height)?);
                }
                mask.subpaths.push(flatten(closed, operation, fill, &knots));
            }
            // A knot or subpath-tail record before any subpath is malformed.
            1 | 2 | 4 | 5 => return None,
            6 | 7 => r.skip(24).ok()?,
            8 => {
                r.u16().ok()?;
                r.skip(22).ok()?;
            }
            _ => return None,
        }
    }
    if has_operations {
        for subpath in &mut mask.subpaths {
            subpath.path_operation = decode_operation(subpath.operation);
        }
    }
    Some(mask)
}

fn read_knot(r: &mut Reader, width: u32, height: u32) -> Option<Knot> {
    Some(Knot {
        preceding: read_point(r, width, height)?,
        anchor: read_point(r, width, height)?,
        leaving: read_point(r, width, height)?,
    })
}

/// Read one `(y, x)` 8.24 pair and return it as 1/256-pixel `[x, y]`.
fn read_point(r: &mut Reader, width: u32, height: u32) -> Option<[i32; 2]> {
    let y = r.i32().ok()?;
    let x = r.i32().ok()?;
    Some([scale(x, width), scale(y, height)])
}

fn scale(raw: i32, extent: u32) -> i32 {
    (raw as f64 / FIXED_ONE * extent as f64 * 256.0).round() as i32
}

/// Flatten a subpath's Bezier knots into a closed polyline.
///
/// `ponytail:` a fixed 16 segments per cubic; the result is exact for polygonal
/// masks and faceted on tight curves. Upgrade to adaptive flatness if curved
/// vector masks show visible faceting.
fn flatten(closed: bool, operation: i16, fill: u16, knots: &[Knot]) -> VectorSubpath {
    let fill_rule = if fill == 2 {
        VectorFillRule::NonZero
    } else {
        VectorFillRule::EvenOdd
    };
    let mut points = Vec::new();
    let n = knots.len();
    if n > 0 {
        points.push(knots[0].anchor);
        let segments = if closed { n } else { n - 1 };
        for i in 0..segments {
            let from = &knots[i];
            let to = &knots[(i + 1) % n];
            // A straight segment (handles on their anchors) is one edge.
            if from.leaving == from.anchor && to.preceding == to.anchor {
                points.push(to.anchor);
                continue;
            }
            for step in 1..=SUBDIVISIONS {
                let t = step as f64 / SUBDIVISIONS as f64;
                points.push(cubic(from.anchor, from.leaving, to.preceding, to.anchor, t));
            }
        }
    }
    VectorSubpath {
        path_operation: Default::default(),
        closed,
        operation,
        fill_rule,
        points,
    }
}

/// Evaluate one cubic Bezier segment (integer 1/256-pixel controls).
fn cubic(p0: [i32; 2], p1: [i32; 2], p2: [i32; 2], p3: [i32; 2], t: f64) -> [i32; 2] {
    let u = 1.0 - t;
    let mut out = [0i32; 2];
    for c in 0..2 {
        let a = p0[c] as f64;
        let b = p1[c] as f64;
        let d = p2[c] as f64;
        let e = p3[c] as f64;
        out[c] = (u * u * u * a + 3.0 * u * u * t * b + 3.0 * u * t * t * d + t * t * t * e).round()
            as i32;
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{Document, Layer, LayerBlock, LayerMask, PsdRect, RawChannel};

    fn mask_layer(data: Vec<u8>) -> Layer {
        crate::layer_from_parts(pictura_core::LayerParts {
            extra_blocks: vec![LayerBlock {
                key: *b"vmsk",
                data: data.into(),
            }],
            ..Default::default()
        })
    }

    fn resolve(data: Vec<u8>) -> Option<VectorMask> {
        let mut layers = LayerStack::from_layers(vec![mask_layer(data)]);
        resolve_vector_masks(&mut layers, 8, 8);
        layers[0].vector_mask.take()
    }

    fn mask_layer_with(key: &[u8; 4], data: Vec<u8>) -> Layer {
        crate::layer_from_parts(pictura_core::LayerParts {
            extra_blocks: vec![LayerBlock {
                key: *key,
                data: data.into(),
            }],
            ..Default::default()
        })
    }

    fn resolve_layer(layer: Layer) -> Option<VectorMask> {
        let mut layers = LayerStack::from_layers(vec![layer]);
        resolve_vector_masks(&mut layers, 8, 8);
        layers[0].vector_mask.take()
    }

    fn resolve_layer_with_blocks(layer: Layer) -> (Option<VectorMask>, Layer) {
        let mut layers = LayerStack::from_layers(vec![layer]);
        resolve_vector_masks(&mut layers, 8, 8);
        let mask = layers[0].vector_mask.take();
        (mask, layers[0].clone())
    }

    /// A version-3 body holding one closed rectangle through `corners`
    /// (y, x) in an 8x8 document.
    fn rectangle_body(corners: &[(u32, u32)]) -> Vec<u8> {
        let mut data = header(3, 0);
        data.extend_from_slice(&0u16.to_be_bytes());
        data.extend_from_slice(&(corners.len() as u16).to_be_bytes());
        data.extend_from_slice(&1i16.to_be_bytes());
        data.extend_from_slice(&1u16.to_be_bytes());
        data.extend_from_slice(&[0u8; 18]);
        for (y, x) in corners {
            data.extend_from_slice(&1u16.to_be_bytes());
            for value in [
                ((*y as f64 / 8.0) * FIXED_ONE) as i32,
                ((*x as f64 / 8.0) * FIXED_ONE) as i32,
            ]
            .repeat(3)
            {
                data.extend_from_slice(&value.to_be_bytes());
            }
        }
        data.extend_from_slice(&6u16.to_be_bytes());
        data.extend_from_slice(&[0u8; 24]);
        data
    }

    fn header(version: u32, flags: u32) -> Vec<u8> {
        let mut v = version.to_be_bytes().to_vec();
        v.extend_from_slice(&flags.to_be_bytes());
        v
    }

    /// Resolve a layer carrying a parseable `vmsk`, with the predicate's other
    /// inputs varied: record bit 4, the raster mask flags, and raw channel ids.
    fn resolve_source(
        pixel_data_irrelevant: bool,
        mask_flags: u8,
        raw_ids: &[i16],
    ) -> Option<VectorMask> {
        let mut layers =
            LayerStack::from_layers(vec![crate::layer_from_parts(pictura_core::LayerParts {
                pixel_data_irrelevant,
                mask: Some(LayerMask {
                    flags: mask_flags,
                    ..Default::default()
                }),
                raw_channels: raw_ids
                    .iter()
                    .map(|&id| RawChannel {
                        id,
                        data: Vec::new().into(),
                    })
                    .collect(),
                extra_blocks: vec![LayerBlock {
                    key: *b"vmsk",
                    data: header(3, 0).into(),
                }],
                ..Default::default()
            })]);
        resolve_vector_masks(&mut layers, 8, 8);
        layers[0].vector_mask.take()
    }

    #[test]
    fn a_rendered_source_path_does_not_become_a_vector_mask() {
        assert!(resolve_source(false, 0x08, &[]).is_none());
    }

    #[test]
    fn a_pixel_data_irrelevant_layer_keeps_its_outline() {
        assert!(resolve_source(true, 0x08, &[]).is_some());
    }

    #[test]
    fn a_real_user_mask_channel_keeps_the_vector_view() {
        assert!(resolve_source(false, 0x08, &[-3]).is_some());
    }

    #[test]
    fn an_ordinary_raster_mask_keeps_the_vector_view() {
        assert!(resolve_source(false, 0, &[]).is_some());
    }

    #[test]
    fn rectangle_decodes_to_a_closed_subpath() {
        // One closed subpath with 4 corner knots at (0,0)-(6,6) in an 8x8 doc.
        let mut data = header(3, 0);
        data.extend_from_slice(&0u16.to_be_bytes());
        data.extend_from_slice(&4u16.to_be_bytes()); // knot count
        data.extend_from_slice(&1i16.to_be_bytes()); // operation
        data.extend_from_slice(&1u16.to_be_bytes()); // fill-rule field
        data.extend_from_slice(&[0u8; 18]);
        for (y, x) in [(0u32, 0u32), (0, 6), (6, 6), (6, 0)] {
            data.extend_from_slice(&1u16.to_be_bytes());
            for value in [
                ((y as f64 / 8.0) * FIXED_ONE) as i32,
                ((x as f64 / 8.0) * FIXED_ONE) as i32,
            ]
            .repeat(3)
            {
                data.extend_from_slice(&value.to_be_bytes());
            }
        }
        data.extend_from_slice(&6u16.to_be_bytes());
        data.extend_from_slice(&[0u8; 24]);

        let mask = resolve(data).expect("decodes");
        assert_eq!(mask.subpaths.len(), 1);
        let sub = &mask.subpaths[0];
        assert!(sub.closed);
        assert_eq!(sub.operation, 1);
        assert_eq!(sub.fill_rule, VectorFillRule::EvenOdd);
        assert!(sub.points.contains(&[0, 0]));
        assert!(sub.points.contains(&[6 * 256, 6 * 256]));
    }

    #[test]
    fn an_authored_mask_decodes_to_the_same_outline() {
        let square = pictura_core::shape::outline(
            pictura_core::shape::ShapeOptions::new(
                pictura_core::shape::ShapeKind::Rectangle,
                0.0,
                3,
            ),
            (2.0, 1.0),
            (6.0, 7.0),
            false,
            false,
        )
        .unwrap();
        let data = encode_vector_mask(&[square], 8, 8);
        let mask = decode_vector_mask(&data, 8, 8).expect("decodes");
        assert!(!mask.invert && !mask.disabled);
        assert_eq!(mask.subpaths.len(), 1);
        let sub = &mask.subpaths[0];
        assert!(sub.closed);
        assert_eq!(sub.operation, 1);
        assert_eq!(sub.fill_rule, VectorFillRule::EvenOdd);
        for corner in [[2, 1], [6, 1], [6, 7], [2, 7]] {
            assert!(sub.points.contains(&[corner[0] * 256, corner[1] * 256]));
        }
    }

    #[test]
    fn authored_curves_decode_back_to_the_same_anchors() {
        let options =
            pictura_core::shape::ShapeOptions::new(pictura_core::shape::ShapeKind::Ellipse, 0.0, 3);
        let ellipse =
            pictura_core::shape::outline_in_box(options, (16.0, 32.0, 64.0, 32.0)).unwrap();
        let data = encode_vector_mask(std::slice::from_ref(&ellipse), 128, 128);
        let back = decode_vector_mask_paths(&data, 128, 128).expect("decodes");
        assert_eq!(back.len(), 1);
        assert!(back[0].closed);
        for (a, b) in back[0].points.iter().zip(&ellipse.points) {
            assert!(a.smooth && b.smooth);
            let close =
                |p: (f64, f64), q: (f64, f64)| (p.0 - q.0).abs() < 1e-4 && (p.1 - q.1).abs() < 1e-4;
            assert!(close(a.anchor, b.anchor));
            assert!(close(a.in_handle.unwrap(), b.in_handle.unwrap()));
            assert!(close(a.out_handle.unwrap(), b.out_handle.unwrap()));
        }
        assert_eq!(decode_vector_mask_paths(&[0, 0, 0, 2], 8, 8), None);
    }

    #[test]
    fn view_encoder_preserves_operation_fill_and_vertices() {
        let subpaths = vec![VectorSubpath {
            path_operation: Default::default(),
            closed: true,
            operation: 3,
            fill_rule: VectorFillRule::NonZero,
            points: vec![[0, 0], [512, 0], [512, 512]],
        }];
        let data = encode_vector_mask_view(&subpaths, 8, 8);
        let mask = decode_vector_mask(&data, 8, 8).expect("decodes");
        let sub = &mask.subpaths[0];
        assert!(sub.closed);
        assert_eq!(sub.operation, 3);
        assert_eq!(sub.fill_rule, VectorFillRule::NonZero);
        assert!(sub.points.contains(&[512, 512]));
    }

    #[test]
    fn flags_set_invert_and_disable() {
        assert!(resolve(header(3, 0x01)).unwrap().invert);
        assert!(resolve(header(3, 0x04)).unwrap().disabled);
        assert!(!resolve(header(3, 0x02)).unwrap().invert);
    }

    #[test]
    fn fill_rule_marker_two_is_non_zero() {
        let mut data = header(3, 0);
        data.extend_from_slice(&0u16.to_be_bytes());
        data.extend_from_slice(&0u16.to_be_bytes()); // zero knots
        data.extend_from_slice(&1i16.to_be_bytes());
        data.extend_from_slice(&2u16.to_be_bytes()); // ag-psd marker
        data.extend_from_slice(&[0u8; 18]);
        let mask = resolve(data).unwrap();
        assert_eq!(mask.subpaths[0].fill_rule, VectorFillRule::NonZero);
    }

    #[test]
    fn fill_rule_field_zero_is_even_odd() {
        let mut data = header(3, 0);
        data.extend_from_slice(&0u16.to_be_bytes());
        data.extend_from_slice(&0u16.to_be_bytes()); // zero knots
        data.extend_from_slice(&1i16.to_be_bytes());
        data.extend_from_slice(&0u16.to_be_bytes()); // explicit even-odd field
        data.extend_from_slice(&[0u8; 18]);
        let mask = resolve(data).unwrap();
        assert_eq!(mask.subpaths[0].fill_rule, VectorFillRule::EvenOdd);
    }

    #[test]
    fn malformed_blocks_are_unset() {
        assert!(resolve(header(2, 0)).is_none(), "bad version");
        assert!(
            resolve(header(3, 0)).is_some_and(|m| m.subpaths.is_empty()),
            "a header with no records is an empty mask, not malformed"
        );

        let mut unknown = header(3, 0);
        unknown.extend_from_slice(&9u16.to_be_bytes());
        unknown.extend_from_slice(&[0u8; 24]);
        assert!(resolve(unknown).is_none(), "unknown selector");

        let mut knot_without_subpath = header(3, 0);
        knot_without_subpath.extend_from_slice(&1u16.to_be_bytes());
        knot_without_subpath.extend_from_slice(&[0u8; 24]);
        assert!(
            resolve(knot_without_subpath).is_none(),
            "knot without subpath"
        );

        let mut truncated = header(3, 0);
        truncated.extend_from_slice(&0u16.to_be_bytes());
        truncated.extend_from_slice(&4u16.to_be_bytes()); // claims 4 knots
        truncated.extend_from_slice(&1i16.to_be_bytes());
        truncated.extend_from_slice(&1u16.to_be_bytes());
        truncated.extend_from_slice(&[0u8; 18]);
        assert!(resolve(truncated).is_none(), "missing knots");
    }

    #[test]
    fn a_vsms_block_decodes_when_vmsk_is_absent() {
        let data = rectangle_body(&[(1, 1), (1, 5), (5, 5), (5, 1)]);
        let mask = resolve_layer(mask_layer_with(b"vsms", data)).expect("decodes");
        assert_eq!(mask.subpaths.len(), 1);
        assert!(mask.subpaths[0].points.contains(&[256, 256]));
        assert!(mask.subpaths[0].points.contains(&[5 * 256, 5 * 256]));
    }

    #[test]
    fn vmsk_wins_when_both_blocks_exist() {
        let vmsk = rectangle_body(&[(1, 1), (1, 3), (3, 3), (3, 1)]);
        let vsms = rectangle_body(&[(2, 2), (2, 6), (6, 6), (6, 2)]);
        let mut layer = mask_layer_with(b"vmsk", vmsk);
        crate::edit_layer(layer.as_mut(), |parts| {
            parts.extra_blocks.push(LayerBlock {
                key: *b"vsms",
                data: vsms.into(),
            })
        });

        let mask = resolve_layer(layer).expect("decodes");
        assert!(mask.subpaths[0].points.contains(&[3 * 256, 3 * 256]));
        assert!(!mask.subpaths[0].points.contains(&[6 * 256, 6 * 256]));
    }

    #[test]
    fn a_malformed_vsms_block_is_unset_and_preserved() {
        let mut unknown_selector = header(3, 0);
        unknown_selector.extend_from_slice(&9u16.to_be_bytes());
        unknown_selector.extend_from_slice(&[0u8; 24]);

        let mut truncated_knot = header(3, 0);
        truncated_knot.extend_from_slice(&0u16.to_be_bytes());
        truncated_knot.extend_from_slice(&1u16.to_be_bytes());
        truncated_knot.extend_from_slice(&1i16.to_be_bytes());
        truncated_knot.extend_from_slice(&1u16.to_be_bytes());
        truncated_knot.extend_from_slice(&[0u8; 18]);
        truncated_knot.extend_from_slice(&1u16.to_be_bytes());
        truncated_knot.extend_from_slice(&[0u8; 4]);

        for (label, bad) in [
            ("version 2", header(2, 0)),
            ("unknown selector", unknown_selector),
            ("truncated knot", truncated_knot),
        ] {
            let (mask, layer) = resolve_layer_with_blocks(mask_layer_with(b"vsms", bad.clone()));
            assert!(mask.is_none(), "{label}: the view is unset");
            assert_eq!(
                layer
                    .extra_block(b"vsms")
                    .expect("preserved")
                    .data
                    .as_slice(),
                bad.as_slice(),
                "{label}: the raw block is preserved"
            );
        }
    }

    #[test]
    fn a_valid_vmsk_wins_over_a_malformed_vsms() {
        let vmsk = rectangle_body(&[(1, 1), (1, 3), (3, 3), (3, 1)]);
        let bad = header(2, 0);
        let mut layer = mask_layer_with(b"vmsk", vmsk.clone());
        crate::edit_layer(layer.as_mut(), |parts| {
            parts.extra_blocks.push(LayerBlock {
                key: *b"vsms",
                data: bad.clone().into(),
            })
        });

        let (mask, layer) = resolve_layer_with_blocks(layer);
        let mask = mask.expect("vmsk decodes");
        assert!(mask.subpaths[0].points.contains(&[3 * 256, 3 * 256]));
        assert_eq!(
            layer
                .extra_block(b"vmsk")
                .expect("preserved")
                .data
                .as_slice(),
            vmsk.as_slice()
        );
        assert_eq!(
            layer
                .extra_block(b"vsms")
                .expect("preserved")
                .data
                .as_slice(),
            bad.as_slice()
        );
    }

    #[test]
    fn a_malformed_vmsk_does_not_fall_back_to_vsms() {
        let bad = header(2, 0);
        let vsms = rectangle_body(&[(1, 1), (1, 5), (5, 5), (5, 1)]);
        let mut layer = mask_layer_with(b"vmsk", bad.clone());
        crate::edit_layer(layer.as_mut(), |parts| {
            parts.extra_blocks.push(LayerBlock {
                key: *b"vsms",
                data: vsms.clone().into(),
            })
        });

        let (mask, layer) = resolve_layer_with_blocks(layer);
        assert!(mask.is_none(), "no fallback past a present vmsk");
        assert_eq!(
            layer
                .extra_block(b"vmsk")
                .expect("preserved")
                .data
                .as_slice(),
            bad.as_slice()
        );
        assert_eq!(
            layer
                .extra_block(b"vsms")
                .expect("preserved")
                .data
                .as_slice(),
            vsms.as_slice()
        );
    }

    #[test]
    fn a_vsms_block_round_trips_verbatim() {
        let data = rectangle_body(&[(1, 1), (1, 5), (5, 5), (5, 1)]);
        let mut doc = Document::from_rgba("Base", 8, 8, &[255; 8 * 8 * 4]);
        // The reader reconstructs an RGB merged composite with three planes;
        // match that here so whole-document equality can hold.
        doc.composite
            .replace(pictura_core::PixelBuffer {
                width: 8,
                height: 8,
                channels: 3,
                data: vec![255u8; 8 * 8 * 3].into(),
            })
            .expect("valid composite");
        let mut shape = doc.layers[0].clone();
        shape.name = "Shape".into();
        shape.rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        };
        crate::edit_layer(shape.as_mut(), |parts| {
            parts.extra_blocks = vec![LayerBlock {
                key: *b"vsms",
                data: data.clone().into(),
            }]
        });
        shape.vector_mask = crate::decode_vector_mask(&data, 8, 8);
        let _ = doc.layers.push(shape);

        let bytes = crate::write_psd(&doc).expect("writes");
        let back = crate::read_psd(&bytes).expect("re-reads");
        let shape = back
            .layers
            .iter()
            .find(|layer| layer.name == "Shape")
            .expect("Shape layer");
        assert!(shape.vector_mask.is_some());
        assert!(shape.extra_block(b"vmsk").is_none());
        assert_eq!(
            shape
                .extra_block(b"vsms")
                .expect("preserved")
                .data
                .as_slice(),
            data.as_slice()
        );
        assert_eq!(back, doc, "the whole document round-trips");
    }
}
