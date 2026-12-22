//! A band composited a tile column at a time where the layers over its opaque
//! base are wholly transparent (#1610).
//!
//! A sparse layer over a Background (brush strokes on an empty layer) spans
//! every band of the canvas, so the band never composites alone and every
//! sample went through the `f32` canvas. In the tile columns where every
//! shown layer above the base is transparent, each blend kernel skips its
//! samples (content alpha `<= 0`), so the column is the base composited
//! alone: its colour, byte for byte, at alpha 255 (see `copy_band`). Only the
//! other columns are composited, from the same first root, each as its own
//! region, which is exact for the plain layers this path accepts.

use pictura_core::{BitDepth, ColorMode, Document, Layer, PsdRect, TILE};

use crate::composite::{channel_plane, to_u8, Canvas};
use crate::composite_knockout::{composite_layers_range, has_knockout};
use crate::composite_plan::{Body, CompositePlan, PlanNode};
use crate::composite_region::{first_shown_root, opaque_over, plain};

/// Composite the band `region` from root `start` into `out` (red, green,
/// blue, alpha rows of `region`'s width), copying `start`'s colour in the
/// tile columns where every shown root above it is transparent. False,
/// writing nothing, when no column is, or when the stack is not an opaque
/// plain base under plain 8-bit RGB layers.
pub(crate) fn composite_bare_columns(
    plan: &CompositePlan<'_>,
    doc: &Document,
    region: PsdRect,
    clip: PsdRect,
    start: usize,
    out: [&mut [u8]; 4],
) -> bool {
    if doc.depth != BitDepth::Eight
        || doc.mode != ColorMode::Rgb
        || doc.layers.iter().any(has_knockout)
    {
        return false;
    }
    let shown = |node: &&PlanNode<'_>| !matches!(node.body, Body::Hidden);
    let Some(rest) = plan.roots.get(start + 1..) else {
        return false;
    };
    let above: Vec<&PlanNode<'_>> = rest.iter().filter(shown).collect();
    if above
        .iter()
        .any(|node| !plain(node) || node.sources.as_ref().is_none_or(|s| s.any_native()))
    {
        return false;
    }
    let columns = bare_columns(&above, region);
    if !columns.iter().any(|&(_, _, bare)| bare) {
        return false;
    }
    let base = &plan.roots[start];
    let Some(colour) = base_planes(base.layer, region) else {
        return false;
    };
    if !opaque_over(base, region) {
        return false;
    }
    let w = region.width() as usize;
    let h = region.height() as usize;
    let [r, g, b, a] = out;
    let rect = base.layer.rect;
    let lw = rect.width() as usize;
    for (left, right, bare) in columns {
        let at = (left - region.left) as usize;
        let cw = (right - left) as usize;
        if bare {
            let xs = (left - rect.left) as usize..(right - rect.left) as usize;
            for (dst, plane) in [&mut *r, &mut *g, &mut *b].into_iter().zip(colour) {
                for y in 0..h {
                    let ly = (region.top - rect.top) as usize + y;
                    let row = y * w + at;
                    plane.read_rect_into(xs.clone(), ly..ly + 1, lw, &mut dst[row..row + cw]);
                }
            }
            for y in 0..h {
                a[y * w + at..y * w + at + cw].fill(255);
            }
            continue;
        }
        let mut canvas = Canvas::new_region(left, region.top, cw, h);
        canvas.clip = clip;
        canvas.effect_region = crate::composite_plan::effect_region_for(doc, clip);
        composite_layers_range(&mut canvas, doc, plan, start, plan.roots.len());
        for (i, p) in canvas.px.iter().enumerate() {
            let o = (i / cw) * w + at + i % cw;
            r[o] = to_u8(p.r);
            g[o] = to_u8(p.g);
            b[o] = to_u8(p.b);
            a[o] = to_u8(p.a);
        }
    }
    true
}

fn styled(layer: &Layer) -> bool {
    crate::has_layer_style(layer) || layer.children().iter().any(styled)
}

/// Answers, from tile states alone, the composite of a rectangle every pixel
/// of which is one value (#1610): a reduced display level fills such a block
/// without compositing, premultiplying or halving it.
pub struct CompositeSolid<'a> {
    doc: &'a Document,
    plan: CompositePlan<'a>,
}

impl<'a> CompositeSolid<'a> {
    /// `None` for a document whose composite this never answers: not 8-bit
    /// RGB layers, a knockout, or a layer style. A style would make building
    /// the probe's plan build whole-document effect passes merely to answer
    /// uniform-block questions, which costs far more than the probe saves.
    pub fn new(doc: &'a Document) -> Option<Self> {
        if doc.depth != BitDepth::Eight
            || doc.mode != ColorMode::Rgb
            || doc.layers.is_empty()
            || doc.layers.iter().any(has_knockout)
            || doc.layers.iter().any(styled)
        {
            return None;
        }
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        };
        Some(Self {
            doc,
            plan: CompositePlan::build_banded(doc, whole),
        })
    }

    /// The straight RGBA every pixel of `region` (inside the document)
    /// composites to, when the first root a band of it composites is a plain
    /// opaque layer of one colour there and every shown root above it is
    /// transparent there: the base composited alone, its colour at alpha 255
    /// (see `copy_band`).
    pub fn solid(&self, region: PsdRect) -> Option<[u8; 4]> {
        let (start, _) = first_shown_root(&self.plan, self.doc, region);
        let shown = |node: &&PlanNode<'_>| !matches!(node.body, Body::Hidden);
        let base = self.plan.roots.get(start)?;
        let bare = self.plan.roots[start + 1..]
            .iter()
            .filter(shown)
            .all(|node| {
                plain(node)
                    && node.sources.as_ref().is_some_and(|s| !s.any_native())
                    && transparent_over(node.layer, region)
            });
        if !bare || !opaque_over(base, region) {
            return None;
        }
        let rect = base.layer.rect;
        let (lw, lh) = (rect.width() as usize, rect.height() as usize);
        let xs = (region.left - rect.left) as usize..(region.right - rect.left) as usize;
        let ys = (region.top - rect.top) as usize..(region.bottom - rect.top) as usize;
        let mut px = [255u8; 4];
        for (value, plane) in px.iter_mut().zip(base_planes(base.layer, region)?) {
            if plane.geometry() != Some((lw, lh, 1)) {
                return None;
            }
            *value = plane.uniform_over(xs.clone(), ys.clone())?;
        }
        Some(px)
    }
}

/// `region` cut at the document's tile columns into runs, each with whether
/// every layer of `above` is transparent over it; adjacent runs alike merge.
fn bare_columns(above: &[&PlanNode<'_>], region: PsdRect) -> Vec<(i32, i32, bool)> {
    let tile = TILE as i32;
    let mut columns: Vec<(i32, i32, bool)> = Vec::new();
    let mut left = region.left;
    while left < region.right {
        let right = ((left.div_euclid(tile) + 1) * tile).min(region.right);
        let span = PsdRect {
            left,
            right,
            ..region
        };
        let bare = above.iter().all(|node| transparent_over(node.layer, span));
        match columns.last_mut() {
            Some(last) if last.2 == bare => last.1 = right,
            _ => columns.push((left, right, bare)),
        }
        left = right;
    }
    columns
}

/// Whether `layer` holds no sample of alpha above 0 in `region`: it misses
/// it, or its tiled alpha plane is uniformly 0 there (read from the tile
/// states, never scanned). A layer without an alpha channel is opaque.
fn transparent_over(layer: &Layer, region: PsdRect) -> bool {
    let rect = layer.rect;
    let (left, top) = (region.left.max(rect.left), region.top.max(rect.top));
    let (right, bottom) = (region.right.min(rect.right), region.bottom.min(rect.bottom));
    if right <= left || bottom <= top {
        return true;
    }
    let Some(alpha) = channel_plane(layer, -1) else {
        return false;
    };
    let (lw, lh) = (rect.width() as usize, rect.height() as usize);
    if alpha.geometry() != Some((lw, lh, 1)) {
        return false;
    }
    let xs = (left - rect.left) as usize..(right - rect.left) as usize;
    let ys = (top - rect.top) as usize..(bottom - rect.top) as usize;
    alpha.uniform_over(xs, ys) == Some(0)
}

/// The base's red, green and blue planes when they cover `region` of an RGB
/// layer with no restricted channels.
fn base_planes(layer: &Layer, region: PsdRect) -> Option<[&pictura_core::Plane<u8>; 3]> {
    let rect = layer.rect;
    if !layer.restricted_channels.is_empty()
        || rect.left > region.left
        || rect.top > region.top
        || rect.right < region.right
        || rect.bottom < region.bottom
    {
        return None;
    }
    let lw = rect.width() as usize;
    let rows = (region.bottom - rect.top) as usize;
    let plane = |id| channel_plane(layer, id).filter(|p| p.len() >= rows * lw);
    Some([plane(0)?, plane(1)?, plane(2)?])
}

#[cfg(test)]
#[path = "tests/composite_columns.rs"]
mod tests;
