//! The document-space reach of a layer and the damage of a structural edit.
//!
//! A layer's influence is the union of its content box, its effect reach, a
//! raster-mask extent that confines an adjustment or fill, a fill/shape
//! vector-mask box, and the contiguous clipped run directly above it. An
//! adjustment's vector mask does not confine it. The run matters because
//! [`pictura_core::LayerStack`] releases or re-bases it when a base is removed
//! or moved.
//!
//! A clipped member is different: it only shows through its base's rendered
//! alpha, so the base's own reach bounds the whole run. Reporting that reach
//! keeps a reorder inside the run bounded instead of unioning a full-canvas
//! member. This is safe on both sides of a move because `move_layer_to` unions
//! the before and after reaches: a member that leaves the run is reported
//! unclipped on its side, and a non-clipped base keeps the conservative union
//! with its run (moving the base releases the run).
//!
//! `None` means the reach cannot be proven, so the caller must fall back to the
//! full recomposite. A path that the edit creates is omitted from the before
//! set and included in the after set; a path the edit removes is included only
//! before. A path listed on a side where it should resolve but does not is an
//! unexpected missing path and is unbounded.

use pictura_core::{Document, Layer, PsdRect};
use rayon::prelude::*;

use crate::document_ops::{parent_path, resolve_path};

/// The document pixels whose value can depend on `path`, clipped to the canvas.
///
/// `None` when the path does not resolve, when the reach cannot be proven, or
/// when the document contains a knockout whose base the layer could affect.
pub fn influence(doc: &Document, path: &str) -> Option<PsdRect> {
    // A knockout base is the bottom root layer (or the group-entry backdrop).
    // The layer-local reach cannot prove that a base reassignment stays inside
    // the edited path, so a document with a knockout keeps the full path.
    if doc
        .layers
        .iter()
        .any(crate::composite_knockout::has_knockout)
    {
        return None;
    }
    content_influence(doc, path)
}

/// As [`influence`] for an edit that only rewrites `path`'s pixels in place.
///
/// The stack keeps its order and visibility, so no knockout base is reassigned
/// and every knockout still resolves pixel by pixel: a document with a knockout
/// stays bounded, which a structural edit cannot claim.
pub fn content_influence(doc: &Document, path: &str) -> Option<PsdRect> {
    layer_reach(doc, path, true)
}

/// When the stack stays fixed, clipped members can only show through the
/// base's alpha. No member is released and no knockout base is reassigned.
pub fn in_place_influence(doc: &Document, path: &str) -> Option<PsdRect> {
    layer_reach(doc, path, false)
}

fn layer_reach(doc: &Document, path: &str, include_run: bool) -> Option<PsdRect> {
    let layer = resolve_path(doc, path)?;
    let index: usize = path.rsplit('/').next()?.parse().ok()?;
    let siblings: &[Layer] = match parent_path(path) {
        Some(parent) => resolve_path(doc, parent)?.children(),
        None => &doc.layers,
    };
    // A clipped member is confined to its base's rendered alpha, so the base's
    // reach bounds the whole run. An unbased run (no non-clipped sibling) keeps
    // the conservative union below.
    if layer.clipping {
        if let Some(base) = base_below(siblings, index) {
            return influence_of(doc, &siblings[base])?.clip_to(doc.width, doc.height);
        }
    }
    let mut rect = influence_of(doc, layer)?;
    if !include_run && !layer.clipping {
        return rect.clip_to(doc.width, doc.height);
    }
    for above in siblings.iter().skip(index + 1) {
        if !above.clipping {
            break;
        }
        rect = rect.union(influence_of(doc, above)?);
    }
    rect.clip_to(doc.width, doc.height)
}

/// [`in_place_influence`], trimmed to the inked pixels of a type layer whose
/// raster nearly fills the canvas.
///
/// A paragraph box can be document-sized around a few words. Its transparent
/// pixels composite to nothing, so the trim holds only while the reach is the
/// raster alone: effects keep the untrimmed rectangle.
pub fn ink_influence(doc: &Document, path: &str) -> Option<PsdRect> {
    let rect = in_place_influence(doc, path)?;
    let canvas = area(canvas_rect(doc));
    if area(rect).saturating_mul(4) < canvas.saturating_mul(3) {
        return Some(rect);
    }
    ink_trim(doc, path, rect)
}

/// [`content_influence`], trimmed to the inked pixels of any type layer whose
/// reach is the raster alone, however large its paragraph box is.
///
/// A Move previews and damages the layer it moves; a box of tens of millions of
/// pixels around a few words would make that work proportional to the box, not
/// the words. The alpha scan is bounded by the box, which the move would
/// otherwise composite anyway. Effects, a clipped run, or a non-type layer keep
/// the untrimmed rectangle.
pub fn type_ink_influence(doc: &Document, path: &str) -> Option<PsdRect> {
    let layer = resolve_path(doc, path)?;
    // An effects block makes `paint_bounds` report the canvas, but a type
    // layer's effects draw around its ink, not its paragraph box. With no
    // knockout or clipping and no vector mask, the reach is the ink plus the
    // effect pad.
    if layer.type_tool().is_some()
        && layer.knockout == pictura_core::Knockout::None
        && layer.vector_mask.is_none()
        && (layer.clipping || !clipped_above(doc, path))
    {
        let raster = layer.rect.clip_to(doc.width, doc.height)?;
        let Some(ink) = ink_bounds(layer) else {
            return Some(raster);
        };
        let pad = crate::layer_effects::effects_pad(layer);
        let reach = PsdRect {
            top: ink.top.saturating_sub(pad),
            left: ink.left.saturating_sub(pad),
            bottom: ink.bottom.saturating_add(pad),
            right: ink.right.saturating_add(pad),
        };
        return reach.clip_to(doc.width, doc.height).or(Some(raster));
    }
    let rect = content_influence(doc, path)?;
    ink_trim(doc, path, rect)
}

/// Whether a clipped run sits above `path`, so moving the layer as its base
/// changes those members' clip too.
fn clipped_above(doc: &Document, path: &str) -> bool {
    let Some(index) = path
        .rsplit('/')
        .next()
        .and_then(|s| s.parse::<usize>().ok())
    else {
        return false;
    };
    let siblings: &[Layer] = match parent_path(path) {
        Some(parent) => match resolve_path(doc, parent) {
            Some(layer) => layer.children(),
            None => return false,
        },
        None => &doc.layers,
    };
    siblings
        .iter()
        .skip(index + 1)
        .take_while(|layer| layer.clipping)
        .any(|_| true)
}

/// Trim `rect` (the layer's content reach) to the type layer's ink when the
/// reach is the raster alone.
fn ink_trim(doc: &Document, path: &str, rect: PsdRect) -> Option<PsdRect> {
    let layer = resolve_path(doc, path)?;
    let raster_alone = influence_of(doc, layer) == Some(layer.rect)
        && layer.rect.clip_to(doc.width, doc.height) == Some(rect);
    if layer.type_tool().is_none() || !raster_alone {
        return Some(rect);
    }
    let Some(ink) = ink_bounds(layer) else {
        return Some(rect);
    };
    ink.clip_to(doc.width, doc.height).or(Some(rect))
}

fn area(rect: PsdRect) -> u64 {
    u64::from(rect.width().max(0) as u32) * u64::from(rect.height().max(0) as u32)
}

/// The document rectangle of `layer`'s nonzero alpha, `None` when none inks.
fn ink_bounds(layer: &Layer) -> Option<PsdRect> {
    let width = usize::try_from(layer.rect.width()).ok()?;
    let height = usize::try_from(layer.rect.height()).ok()?;
    let alpha = &layer.channels().iter().find(|c| c.id == -1)?.data;
    let rows = (0..height).into_par_iter().filter_map(|y| {
        let row = alpha.row(y, width)?;
        let first = row.iter().position(|&a| a != 0)?;
        let last = row.iter().rposition(|&a| a != 0)?;
        Some((y, y, first, last))
    });
    let (top, bottom, left, right) =
        rows.reduce_with(|a, b| (a.0.min(b.0), a.1.max(b.1), a.2.min(b.2), a.3.max(b.3)))?;
    Some(PsdRect {
        top: layer.rect.top + top as i32,
        left: layer.rect.left + left as i32,
        bottom: layer.rect.top + bottom as i32 + 1,
        right: layer.rect.left + right as i32 + 1,
    })
}

/// The nearest non-clipped sibling below `index`: the base of the run a clipped
/// layer at `index` belongs to.
fn base_below(siblings: &[Layer], index: usize) -> Option<usize> {
    (0..index).rev().find(|&i| !siblings[i].clipping)
}

fn canvas_rect(doc: &Document) -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height.min(i32::MAX as u32) as i32,
        right: doc.width.min(i32::MAX as u32) as i32,
    }
}

/// The union of [`influence`] over every path; `None` if any path is unbounded.
///
/// The paths are the ones expected to resolve on this side of the edit. The
/// returned rectangles are clipped and overlapping rectangles are merged.
pub fn influence_paths(doc: &Document, paths: &[&str]) -> Option<Vec<PsdRect>> {
    let mut rects = Vec::with_capacity(paths.len());
    for &path in paths {
        rects.push(influence(doc, path)?);
    }
    Some(merge_overlapping(rects))
}

/// As [`influence_paths`] over [`content_influence`].
pub fn content_influence_paths(doc: &Document, paths: &[&str]) -> Option<Vec<PsdRect>> {
    let mut rects = Vec::with_capacity(paths.len());
    for &path in paths {
        rects.push(content_influence(doc, path)?);
    }
    Some(merge_overlapping(rects))
}

/// The union of two optional damage bounds. `None` wins: an unbounded side
/// makes the whole edit unbounded. Omit a side that does not exist instead of
/// passing `None` for it.
pub fn union(a: Option<PsdRect>, b: Option<PsdRect>) -> Option<PsdRect> {
    Some(a?.union(b?))
}

fn influence_of(doc: &Document, layer: &Layer) -> Option<PsdRect> {
    if layer.is_group() {
        let mut rect: Option<PsdRect> = None;
        for child in layer.children() {
            let child = influence_of(doc, child)?;
            rect = Some(match rect {
                None => child,
                Some(current) => current.union(child),
            });
        }
        if let Some(mask) = &layer.mask {
            if mask.data.is_some() {
                rect = Some(rect?.union(mask.rect));
            }
        }
        return rect;
    }
    let rect = crate::layer_effects::paint_bounds(layer, doc)?;
    if crate::layer_effects::is_destructive_adjustment(layer) {
        // An adjustment whose reach is the canvas is unbounded; a mask that
        // confines it is what makes the influence reportable.
        if rect == canvas_rect(doc) {
            return None;
        }
        return Some(rect);
    }
    Some(rect)
}

/// Coalesce overlapping damage while keeping distant targets separate.
pub fn merge_overlapping(rects: Vec<PsdRect>) -> Vec<PsdRect> {
    let mut out: Vec<PsdRect> = Vec::new();
    for mut rect in rects {
        let mut at = 0;
        while at < out.len() {
            if out[at].intersect(rect).is_some() {
                rect = out.remove(at).union(rect);
            } else {
                at += 1;
            }
        }
        out.push(rect);
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{
        BitDepth, BlendMode, Channel, ColorMode, Knockout, LayerMask, LayerStack, VectorMask,
        VectorSubpath,
    };

    const W: u32 = 32;
    const H: u32 = 24;

    fn rect(top: i32, left: i32, width: i32, height: i32) -> PsdRect {
        PsdRect {
            top,
            left,
            bottom: top + height,
            right: left + width,
        }
    }

    fn pixel_layer(name: &str, at: PsdRect, color: u8, alpha: u8) -> Layer {
        let n = (at.width().max(0) * at.height().max(0)) as usize;
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: name.into(),
            rect: at,
            blend: BlendMode::Normal,
            opacity: 255,
            fill: 255,
            visible: true,
            channels: [0i16, 1, 2, -1]
                .map(|id| Channel {
                    id,
                    data: vec![if id == -1 { alpha } else { color }; n].into(),
                })
                .to_vec(),
            ..Default::default()
        })
    }

    fn group(name: &str, children: Vec<Layer>) -> Layer {
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: name.into(),
            is_group: true,
            children: LayerStack::from_layers(children),
            ..Default::default()
        })
    }

    fn masked(rect: PsdRect, feather: f64) -> LayerMask {
        LayerMask {
            rect,
            default_color: 0,
            disabled: false,
            data: Some(vec![255u8; (rect.width() * rect.height()) as usize].into()),
            density: 255,
            feather_bits: feather.to_bits(),
            ..Default::default()
        }
    }

    fn doc(layers: Vec<Layer>) -> Document {
        let mut d = Document::new(W, H, ColorMode::Rgb, BitDepth::Eight);
        d.layers = LayerStack::from_layers(layers);
        d
    }

    fn one_path_rect(doc: &Document, path: &str) -> Option<Vec<PsdRect>> {
        influence_paths(doc, &[path])
    }

    fn total(doc: &Document, paths: &[&str]) -> Option<PsdRect> {
        influence_paths(doc, paths)
            .map(|rects| rects.into_iter().reduce(PsdRect::union).expect("paths"))
    }

    #[test]
    fn structural_delete_uses_influence() {
        let d = doc(vec![
            pixel_layer("bottom", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("small", rect(3, 4, 6, 5), 200, 255),
        ]);
        let damage = one_path_rect(&d, "1").expect("bounded");
        assert_eq!(damage, vec![rect(3, 4, 6, 5)]);
    }

    #[test]
    fn structural_reorder_uses_influence() {
        let mut d = doc(vec![
            pixel_layer("bottom", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("small", rect(3, 4, 6, 5), 200, 255),
            pixel_layer("top", rect(20, 18, 4, 4), 30, 255),
        ]);
        let before = total(&d, &["1"]).expect("bounded before");
        assert!(crate::move_path(&mut d, "1", 1));
        let after = total(&d, &["2"]).expect("bounded after");
        let damage = union(Some(before), Some(after)).expect("bounded");
        assert!(damage.width() >= 6 && damage.height() >= 5);
    }

    #[test]
    fn clipping_run_is_influenced() {
        let d = doc(vec![
            pixel_layer("base", rect(0, 0, 10, 10), 10, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                blend: BlendMode::Multiply,
                ..pictura_core::LayerParts::from(pixel_layer("clip", rect(5, 5, 20, 20), 200, 200))
            }),
        ]);
        let base = influence(&d, "0").expect("bounded");
        assert!(base.left <= 5 && base.top <= 5 && base.right >= 25 && base.bottom >= H as i32);
        // The clipped member is confined to the base, so its own larger reach
        // does not widen the damage.
        assert_eq!(influence(&d, "1"), Some(rect(0, 0, 10, 10)));
    }

    #[test]
    fn clipped_member_reorder_is_bounded_by_the_base() {
        let mut d = doc(vec![
            pixel_layer("background", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("base", rect(4, 5, 6, 7), 20, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer(
                    "clip",
                    rect(0, 0, W as i32, H as i32),
                    30,
                    255,
                ))
            }),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer(
                    "clip2",
                    rect(0, 0, W as i32, H as i32),
                    40,
                    255,
                ))
            }),
        ]);
        let base_rect = rect(4, 5, 6, 7);
        let before = influence(&d, "2").expect("bounded before");
        assert_eq!(before, base_rect);
        assert!(crate::move_path(&mut d, "2", 1));
        assert!(d.layers[3].clipping, "the reorder stays in the run");
        let after = influence(&d, "3").expect("bounded after");
        let damage = union(Some(before), Some(after)).expect("bounded");
        assert_eq!(damage, base_rect);
    }

    #[test]
    fn moving_the_base_out_keeps_the_released_run_covered() {
        let mut d = doc(vec![
            pixel_layer("background", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("base", rect(4, 5, 6, 7), 20, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer(
                    "clip",
                    rect(0, 0, W as i32, H as i32),
                    30,
                    255,
                ))
            }),
        ]);
        let canvas = rect(0, 0, W as i32, H as i32);
        let before = influence(&d, "1").expect("bounded before");
        assert_eq!(before, canvas, "the base move keeps its released run");
        assert!(crate::move_path(&mut d, "1", 1));
        assert!(!d.layers[1].clipping, "the run is released");
        let after = influence(&d, "2").expect("bounded after");
        let damage = union(Some(before), Some(after)).expect("bounded");
        assert_eq!(damage, canvas, "the released run is never under-bounded");
    }

    #[test]
    fn moving_a_clipped_layer_out_covers_old_base_and_own_reach() {
        let mut d = doc(vec![
            pixel_layer("background", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("base", rect(2, 3, 4, 5), 20, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer("clip", rect(10, 20, 5, 4), 30, 255))
            }),
            pixel_layer("top", rect(0, 0, W as i32, H as i32), 40, 255),
        ]);
        let base_rect = rect(2, 3, 4, 5);
        let own_rect = rect(10, 20, 5, 4);
        let before = influence(&d, "2").expect("bounded before");
        assert_eq!(before, base_rect);
        assert!(crate::move_path(&mut d, "2", 1));
        assert!(!d.layers[3].clipping, "leaving the run releases it");
        let after = influence(&d, "3").expect("bounded after");
        assert_eq!(after, own_rect);
        let damage = union(Some(before), Some(after)).expect("bounded");
        assert_eq!(
            damage,
            union(Some(base_rect), Some(own_rect)).expect("union")
        );
    }

    #[test]
    fn releasing_a_clipping_mask_damages_the_freed_run() {
        let mut d = doc(vec![
            pixel_layer("background", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("base", rect(4, 5, 6, 7), 20, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer("member", rect(6, 7, 4, 3), 30, 255))
            }),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer(
                    "freed",
                    rect(0, 0, W as i32, H as i32),
                    40,
                    255,
                ))
            }),
        ]);
        let canvas = rect(0, 0, W as i32, H as i32);
        // The clicked middle member frees itself and the full-canvas member
        // above it; the damage refs must include both.
        let freed = crate::clipping_release_paths(&d, &["2"]);
        assert!(
            freed.contains(&"3".to_string()),
            "the run above the clicked member is freed: {freed:?}"
        );
        let refs: Vec<&str> = freed.iter().map(String::as_str).collect();

        let clicked_before =
            influence_paths(&d, &["2"]).and_then(|r| r.into_iter().reduce(PsdRect::union));
        let before = influence_paths(&d, &refs).and_then(|r| r.into_iter().reduce(PsdRect::union));
        assert_eq!(crate::release_clipping_mask(&mut d, &["2"]), 2);
        assert!(!d.layers[2].clipping && !d.layers[3].clipping);
        let clicked_after =
            influence_paths(&d, &["2"]).and_then(|r| r.into_iter().reduce(PsdRect::union));
        let after = influence_paths(&d, &refs).and_then(|r| r.into_iter().reduce(PsdRect::union));

        let clicked_damage = union(clicked_before, clicked_after).expect("bounded");
        assert_ne!(
            clicked_damage, canvas,
            "clicking only the member under-bounds the freed full-canvas layer"
        );
        let damage = union(before, after).expect("bounded");
        assert_eq!(damage, canvas, "the freed full-canvas layer is covered");

        let full = crate::composite_rgba(&d);
        let region = crate::composite_region::composite_rgba_region(
            &d,
            damage.left as u32,
            damage.top as u32,
            damage.width() as u32,
            damage.height() as u32,
        );
        assert_eq!(region, sub_buffer(&full, damage));
    }

    #[test]
    fn unbased_clipped_run_keeps_the_conservative_union() {
        let d = doc(vec![
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer("clip", rect(0, 0, 10, 10), 10, 255))
            }),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer("clip2", rect(20, 10, 5, 5), 20, 255))
            }),
        ]);
        assert_eq!(influence(&d, "0"), Some(rect(0, 0, 15, 24)));
    }

    #[test]
    fn bounded_clipping_damage_matches_the_full_composite() {
        let d = doc(vec![
            pixel_layer("background", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("base", rect(4, 5, 10, 8), 20, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer(
                    "clip",
                    rect(0, 0, W as i32, H as i32),
                    200,
                    255,
                ))
            }),
        ]);
        let damage = influence(&d, "2").expect("bounded");
        let full = crate::composite_rgba(&d);
        let region = crate::composite_region::composite_rgba_region(
            &d,
            damage.left as u32,
            damage.top as u32,
            damage.width() as u32,
            damage.height() as u32,
        );
        assert_eq!(region, sub_buffer(&full, damage));
    }

    fn sub_buffer(full: &pictura_core::PixelBuffer, rect: PsdRect) -> pictura_core::PixelBuffer {
        let (rw, rh) = (rect.width() as u32, rect.height() as u32);
        let plane = (full.width * full.height) as usize;
        let mut out = pictura_core::PixelBuffer::new(rw, rh, 4);
        for channel in 0..4 {
            for row in 0..rh as usize {
                let src = channel * plane
                    + (rect.top as usize + row) * full.width as usize
                    + rect.left as usize;
                let dst = channel * (rw * rh) as usize + row * rw as usize;
                out.data[dst..dst + rw as usize]
                    .copy_from_slice(&full.data[src..src + rw as usize]);
            }
        }
        out
    }

    #[test]
    fn group_and_ungroup_are_bounded() {
        let d = doc(vec![group(
            "g",
            vec![
                pixel_layer("a", rect(2, 3, 4, 5), 10, 255),
                pixel_layer("b", rect(10, 12, 6, 7), 20, 255),
            ],
        )]);
        assert_eq!(influence(&d, "0").expect("bounded"), rect(2, 3, 15, 15));

        let mut d = doc(vec![group(
            "g",
            vec![
                pixel_layer("a", rect(2, 3, 4, 5), 10, 255),
                pixel_layer("b", rect(10, 12, 6, 7), 20, 255),
            ],
        )]);
        assert_eq!(crate::ungroup_paths(&mut d, &["0"]), 1);
        let after = influence_paths(&d, &["0", "1"]).expect("bounded children");
        assert_eq!(after.len(), 2);
        assert!(after.contains(&rect(2, 3, 4, 5)));
        assert!(after.contains(&rect(10, 12, 6, 7)));
    }

    #[test]
    fn duplicate_and_insertion_are_bounded() {
        let mut d = doc(vec![
            pixel_layer("bottom", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("small", rect(3, 4, 6, 5), 200, 255),
        ]);
        let created = crate::duplicate_layer(&mut d, 1);
        assert_eq!(created, 2);
        assert_eq!(influence(&d, "2").expect("bounded"), rect(3, 4, 6, 5));

        let rgba = [255u8; 4 * 4 * 4];
        let inserted = crate::add_raster_layer_from_rgba(&mut d, "inserted", 4, 4, &rgba);
        assert!(!inserted.is_empty());
        assert_eq!(influence(&d, &inserted).expect("bounded"), rect(0, 0, 4, 4));
    }

    #[test]
    fn unmasked_adjustment_is_unbounded() {
        let d = doc(vec![pictura_codec::layer_from_parts(
            pictura_core::LayerParts {
                name: "adjustment".into(),
                adjustment: Some(crate::encode_brightness_contrast(10, 0)),
                rect: rect(0, 0, W as i32, H as i32),
                ..Default::default()
            },
        )]);
        assert_eq!(influence(&d, "0"), None);
    }

    #[test]
    fn feathered_adjustment_is_bounded() {
        let mask = masked(rect(16, 20, 4, 4), 8.0);
        let d = doc(vec![pictura_codec::layer_from_parts(
            pictura_core::LayerParts {
                name: "adjustment".into(),
                adjustment: Some(crate::encode_brightness_contrast(10, 0)),
                rect: rect(0, 0, W as i32, H as i32),
                mask: Some(mask),
                ..Default::default()
            },
        )]);
        let damage = influence(&d, "0").expect("bounded");
        assert!(damage.width() > 4 && damage.height() > 4);
        assert!(damage.left < 20 && damage.top < 16);
    }

    #[test]
    fn unexpected_missing_path_is_unbounded() {
        let d = doc(vec![pixel_layer("a", rect(0, 0, 4, 4), 10, 255)]);
        assert_eq!(influence(&d, "9"), None);
    }

    #[test]
    fn a_content_edit_under_a_knockout_stays_bounded_and_exact() {
        let target = rect(6, 6, 6, 6);
        let mut d = doc(vec![
            pixel_layer("bottom", rect(0, 0, W as i32, H as i32), 10, 255),
            pixel_layer("edited", target, 90, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                knockout: Knockout::Deep,
                ..pictura_core::LayerParts::from(pixel_layer("knockout", rect(4, 4, 8, 8), 20, 128))
            }),
        ]);
        assert_eq!(influence(&d, "1"), None);
        assert_eq!(content_influence(&d, "1"), Some(target));

        d.composite
            .replace(crate::composite_rgba(&d))
            .expect("valid composite");
        d.layers[1].channels_mut()[0].data = vec![200; 36].into();
        let full = crate::composite_rgba(&d);
        let region = crate::composite::composite_rgba_region(&d, 6, 6, 6, 6);
        for (channel, plane) in region.data.chunks(36).enumerate() {
            for (i, value) in plane.iter().enumerate() {
                let (x, y) = (6 + i % 6, 6 + i / 6);
                let at = channel * (W * H) as usize + y * W as usize + x;
                assert_eq!(*value, full.data[at], "channel {channel} at {x},{y}");
            }
        }
    }

    #[test]
    fn a_nearly_canvas_sized_type_box_trims_to_its_ink() {
        let mut d = doc(vec![pixel_layer(
            "bottom",
            rect(0, 0, W as i32, H as i32),
            10,
            255,
        )]);
        let spec = pictura_core::TypeSpec {
            origin: (0.0, 0.0),
            box_bounds: Some([0.0, 0.0, W as f64, H as f64]),
            ..pictura_core::TypeSpec::new("i", "Liberation Sans", 8.0)
        };
        let path = crate::add_type_layer(&mut d, "0", &spec);
        assert!(!path.is_empty());
        let whole = content_influence(&d, &path).expect("bounded");
        assert_eq!(area(whole), u64::from(W * H), "the raster fills the box");
        let ink = ink_influence(&d, &path).expect("bounded");
        assert!(area(ink) * 4 < u64::from(W * H), "{ink:?} is the glyph");

        crate::set_layer_style_value(&mut d.layers[1], "dropShadow.on", 1.0);
        assert_eq!(
            ink_influence(&d, &path),
            content_influence(&d, &path),
            "an effect's reach is not the raster's"
        );
    }

    #[test]
    fn knockout_base_change_is_unbounded() {
        let d = doc(vec![
            pixel_layer("bottom", rect(0, 0, W as i32, H as i32), 10, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                knockout: Knockout::Shallow,
                ..pictura_core::LayerParts::from(pixel_layer("knockout", rect(4, 4, 8, 8), 20, 255))
            }),
        ]);
        assert_eq!(influence(&d, "0"), None);
    }

    #[test]
    fn vector_mask_adjustment_is_unbounded() {
        let mut mask = VectorMask::default();
        mask.subpaths.push(VectorSubpath {
            closed: true,
            points: vec![[512, 512], [1024, 512], [1024, 1024], [512, 1024]],
            ..Default::default()
        });
        let d = doc(vec![pictura_codec::layer_from_parts(
            pictura_core::LayerParts {
                name: "adjustment".into(),
                adjustment: Some(crate::encode_brightness_contrast(10, 0)),
                rect: rect(0, 0, W as i32, H as i32),
                vector_mask: Some(mask),
                ..Default::default()
            },
        )]);
        assert_eq!(influence(&d, "0"), None);
    }

    #[test]
    fn clipping_run_above_a_deleted_base_is_included() {
        let mut d = doc(vec![
            pixel_layer("bottom", rect(0, 0, 10, 10), 10, 255),
            pixel_layer("base", rect(0, 0, 10, 10), 20, 255),
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                clipping: true,
                ..pictura_core::LayerParts::from(pixel_layer("clip", rect(10, 20, 4, 4), 30, 255))
            }),
        ]);
        let damage = influence(&d, "1").expect("bounded");
        assert!(damage.right >= 24 && damage.bottom >= 14);
        assert_eq!(crate::delete_paths_report(&mut d, &["1"]).len(), 1);
    }

    struct Rng(u64);

    impl Rng {
        fn next(&mut self) -> u64 {
            let mut x = self.0;
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            self.0 = x;
            x
        }

        fn below(&mut self, n: usize) -> usize {
            (self.next() % n as u64) as usize
        }
    }

    fn covers(rect: PsdRect, x: i32, y: i32) -> bool {
        x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom
    }

    fn assert_covered(
        before: &pictura_core::PixelBuffer,
        after: &pictura_core::PixelBuffer,
        damage: Option<PsdRect>,
    ) {
        let Some(damage) = damage else {
            return;
        };
        let plane = (before.width * before.height) as usize;
        for (i, (a, b)) in before
            .data
            .as_slice()
            .iter()
            .zip(after.data.as_slice())
            .enumerate()
        {
            if a == b {
                continue;
            }
            let pixel = i % plane;
            let x = (pixel as u32 % before.width) as i32;
            let y = (pixel as u32 / before.width) as i32;
            assert!(
                covers(damage, x, y),
                "changed pixel ({x}, {y}) outside damage {damage:?}"
            );
        }
    }

    fn fixed_doc() -> Document {
        let mut styled = pixel_layer("styled", rect(3, 4, 10, 8), 200, 255);
        crate::set_layer_style_value(&mut styled, "dropShadow.on", 1.0);
        crate::set_layer_style_value(&mut styled, "dropShadow.size", 3.0);
        let clip = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            clipping: true,
            ..pictura_core::LayerParts::from(pixel_layer("clip", rect(0, 0, 12, 10), 120, 200))
        });
        let mut masked_layer = pixel_layer("masked", rect(10, 10, 8, 8), 40, 255);
        masked_layer.mask = Some(masked(rect(10, 10, 8, 8), 3.0));
        let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: "adjustment".into(),
            adjustment: Some(crate::encode_brightness_contrast(20, 0)),
            rect: rect(0, 0, W as i32, H as i32),
            mask: Some(masked(rect(24, 16, 5, 5), 0.0)),
            ..Default::default()
        });
        doc(vec![
            pixel_layer("bottom", rect(0, 0, W as i32, H as i32), 10, 255),
            styled,
            clip,
            group(
                "g",
                vec![
                    pixel_layer("g0", rect(20, 10, 6, 6), 70, 255),
                    pixel_layer("g1", rect(22, 12, 4, 4), 90, 255),
                ],
            ),
            masked_layer,
            adjustment,
        ])
    }

    #[test]
    fn random_structural_edits_are_covered() {
        let mut rng = Rng(0x9e37_79b9_7f4a_7c15);
        let mut d = fixed_doc();
        let mut bounded = 0;
        for _ in 0..24 {
            let before = d.clone();
            let mut after = before.clone();
            let len = before.layers.len();
            let damage: Option<PsdRect> = match rng.below(11) {
                0 => {
                    let i = rng.below(len);
                    let delta = if rng.below(2) == 0 { 1 } else { -1 };
                    let path = i.to_string();
                    let before_rect = total(&before, &[&path]);
                    if !crate::move_path(&mut after, &path, delta) {
                        continue;
                    }
                    let landed = (i as i32 + delta).clamp(0, len as i32 - 1).to_string();
                    union(before_rect, total(&after, &[&landed]))
                }
                1 => {
                    let i = rng.below(len);
                    let created = crate::duplicate_layer(&mut after, i as i32);
                    if created < 0 {
                        continue;
                    }
                    union(
                        total(&before, &[&i.to_string()]),
                        total(&after, &[&created.to_string()]),
                    )
                }
                2 => {
                    let i = 1 + rng.below(len.saturating_sub(1).max(1));
                    if i >= len {
                        continue;
                    }
                    let path = i.to_string();
                    let before_rect = total(&before, &[&path]);
                    if crate::delete_paths_report(&mut after, &[&path]).is_empty() {
                        continue;
                    }
                    before_rect
                }
                3 => {
                    let i = rng.below(len);
                    let path = i.to_string();
                    let damage_rect = total(&before, &[&path]);
                    let Some(layer) = crate::resolve_path_mut(&mut after, &path) else {
                        continue;
                    };
                    layer.visible = !layer.visible;
                    damage_rect
                }
                4 => {
                    let i = rng.below(len.saturating_sub(1).max(1));
                    if i + 1 >= len {
                        continue;
                    }
                    let (a, b) = (i.to_string(), (i + 1).to_string());
                    let before_rect = total(&before, &[&a, &b]);
                    let Some(created) = crate::group_paths(&mut after, &[&a, &b]) else {
                        continue;
                    };
                    union(before_rect, total(&after, &[&created]))
                }
                5 => {
                    let group_index = (0..len).find(|&i| before.layers[i].is_group());
                    let Some(group_index) = group_index else {
                        continue;
                    };
                    let child_count = before.layers[group_index].children().len();
                    if child_count == 0 {
                        continue;
                    }
                    let group_path = group_index.to_string();
                    let before_rect = total(&before, &[&group_path]);
                    if crate::ungroup_paths(&mut after, &[&group_path]) == 0 {
                        continue;
                    }
                    let children: Vec<String> = (0..child_count)
                        .map(|offset| (group_index + offset).to_string())
                        .collect();
                    let refs: Vec<&str> = children.iter().map(String::as_str).collect();
                    union(before_rect, total(&after, &refs))
                }
                6 => {
                    let i = 1 + rng.below(len.saturating_sub(1).max(1));
                    if i >= len {
                        continue;
                    }
                    let path = i.to_string();
                    let before_rect = total(&before, &[&path]);
                    let changed = if before.layers[i].clipping {
                        crate::release_clipping_mask(&mut after, &[&path])
                    } else {
                        crate::create_clipping_mask(&mut after, &[&path])
                    };
                    if changed == 0 {
                        continue;
                    }
                    union(before_rect, total(&after, &[&path]))
                }
                7 => {
                    let path = "1";
                    let before_rect = total(&before, &[path]);
                    let Some(layer) = crate::resolve_path_mut(&mut after, path) else {
                        continue;
                    };
                    let _ = crate::set_layer_style_value(layer, "dropShadow.size", 6.0);
                    union(before_rect, total(&after, &[path]))
                }
                8 => {
                    let path = "5";
                    let before_rect = total(&before, &[path]);
                    let Some(layer) = crate::resolve_path_mut(&mut after, path) else {
                        continue;
                    };
                    pictura_codec::edit_layer(layer, |parts| {
                        parts.adjustment = Some(crate::encode_brightness_contrast(30, 0))
                    });
                    union(before_rect, total(&after, &[path]))
                }
                9 => {
                    let path = "5";
                    let before_rect = total(&before, &[path]);
                    if !crate::set_layer_mask_feather(&mut after, path, 8.0) {
                        continue;
                    }
                    union(before_rect, total(&after, &[path]))
                }
                _ => {
                    let path = "1";
                    let before_rect = total(&before, &[path]);
                    let Some(layer) = crate::resolve_path_mut(&mut after, path) else {
                        continue;
                    };
                    layer.knockout = if layer.knockout == Knockout::None {
                        Knockout::Shallow
                    } else {
                        Knockout::None
                    };
                    union(before_rect, total(&after, &[path]))
                }
            };
            let before_pixels = crate::composite_rgba(&before);
            let after_pixels = crate::composite_rgba(&after);
            assert_covered(&before_pixels, &after_pixels, damage);
            if damage.is_some() {
                bounded += 1;
            }
            d = after;
        }
        assert!(
            bounded > 0,
            "the generated cases exercised the bounded path"
        );
    }

    #[test]
    fn duplicate_and_insertion_paths_are_one_sided() {
        let mut d = doc(vec![pixel_layer("a", rect(0, 0, 4, 4), 10, 255)]);
        let created = crate::duplicate_layer(&mut d, 0);
        assert_eq!(created, 1);
        assert_eq!(influence(&d, "0"), Some(rect(0, 0, 4, 4)));
        assert_eq!(influence(&d, "1"), Some(rect(0, 0, 4, 4)));
    }
}
