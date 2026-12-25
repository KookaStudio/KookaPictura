use super::hit_testing::mask_target_base;
use pictura_core::{Document, Layer, PsdRect};

/// `shape` feathered by `radius`, moved through untouched when there is no
/// feather: [`Selection::feather`] would clone a document-sized mask.
pub(super) fn feathered(
    shape: pictura_select::Selection,
    radius: f64,
) -> pictura_select::Selection {
    if radius > 0.0 {
        shape.feather(radius)
    } else {
        shape
    }
}
/// [`feathered`] for a shape that covers exactly `bounds` (`None`: nothing),
/// with the box the result is zero outside: the feather blurs only the shape's
/// reach, and an unfeathered shape keeps its bounds tight.
pub(super) fn feathered_within(
    shape: pictura_select::Selection,
    bounds: Option<pictura_core::PsdRect>,
    radius: f64,
) -> (
    pictura_select::Selection,
    Option<super::impl_selection::ShapeBox>,
) {
    let empty = pictura_core::PsdRect::default();
    let Some(bounds) = bounds else {
        let boxed = super::impl_selection::ShapeBox {
            zero_outside: empty,
            tight: true,
        };
        return (shape, Some(boxed));
    };
    if radius > 0.0 {
        let (soft, window) = shape.feather_within(radius, bounds);
        let boxed = super::impl_selection::ShapeBox {
            zero_outside: window.unwrap_or(empty),
            tight: false,
        };
        (soft, Some(boxed))
    } else {
        let boxed = super::impl_selection::ShapeBox {
            zero_outside: bounds,
            tight: true,
        };
        (shape, Some(boxed))
    }
}
/// Whether the layer (or a descendant) carries a layer-effects block.
///
/// An effect (drop shadow, glow, stroke, …) spills outside the layer's `rect`,
/// so a bounded region refresh cannot repair it. Mirrors the region compositor's
/// own conservative check (`pictura_render::composite`): a disabled effect still
/// counts.
pub(super) fn layer_has_effects(layer: &Layer) -> bool {
    pictura_render::has_layer_style(layer) || layer.children().iter().any(layer_has_effects)
}

/// The paint-change reach of the layer at `path`, or 0 when it does not resolve.
pub(super) fn paint_pad_for(doc: &pictura_core::Document, path: &str) -> i32 {
    pictura_render::resolve_path(doc, path)
        .map(pictura_render::paint_reach)
        .unwrap_or(0)
}

/// The paint-change reach plus the mask feather reach of the layer at `path`.
pub(super) fn mask_paint_pad_for(doc: &pictura_core::Document, path: &str) -> i32 {
    let Some(layer) = pictura_render::resolve_path(doc, mask_target_base(path)) else {
        return 0;
    };
    pictura_render::paint_reach(layer)
        + layer
            .mask
            .as_ref()
            .map(pictura_render::mask_feather_reach)
            .unwrap_or(0)
}

/// A stroke's dirty area as a document-space bitmap of [`pictura_render::TILE`]
/// cells. The commit decomposes it into disjoint rectangles so a diagonal stroke
/// composites its tiles, not its whole bounding box.
#[derive(Default)]
pub(super) struct TileSet {
    cols: usize,
    rows: usize,
    set: Vec<bool>,
}

impl TileSet {
    pub(super) fn reset(&mut self, width: u32, height: u32) {
        let tile = pictura_render::TILE as usize;
        self.cols = (width as usize).div_ceil(tile);
        self.rows = (height as usize).div_ceil(tile);
        self.set.clear();
        self.set.resize(self.cols * self.rows, false);
    }

    pub(super) fn mark(&mut self, rect: PsdRect) {
        if self.cols == 0 || self.rows == 0 || rect.right <= rect.left || rect.bottom <= rect.top {
            return;
        }
        let tile = pictura_render::TILE as usize;
        let x0 = rect.left.max(0) as usize / tile;
        let y0 = rect.top.max(0) as usize / tile;
        let x1 = (rect.right.max(0) as usize).div_ceil(tile).min(self.cols);
        let y1 = (rect.bottom.max(0) as usize).div_ceil(tile).min(self.rows);
        for y in y0..y1 {
            for x in x0..x1 {
                self.set[y * self.cols + x] = true;
            }
        }
    }

    /// The union of the marked tiles, or `None` when none are marked. A paint
    /// commit uses it as the history hint: the pending refresh may be only the
    /// last fringe, while history must cover the whole stroke.
    pub(super) fn bounds(&self) -> Option<PsdRect> {
        let tile = pictura_render::TILE;
        let mut bounds: Option<PsdRect> = None;
        for y in 0..self.rows {
            for x in 0..self.cols {
                if !self.set[y * self.cols + x] {
                    continue;
                }
                let rect = tile_rect(x, x + 1, y, y + 1, tile);
                bounds = Some(match bounds {
                    None => rect,
                    Some(current) => current.union(rect),
                });
            }
        }
        bounds
    }

    /// The dirty tiles as disjoint rectangles, or `[union]` when the area is not
    /// worth decomposing: one rectangle, more than the cap, or the rectangles
    /// filling most of their bounding box.
    pub(super) fn regions(self, union: PsdRect) -> Vec<PsdRect> {
        if self.cols == 0 || self.rows == 0 {
            return vec![union];
        }
        let tile = pictura_render::TILE;
        let mut rects: Vec<PsdRect> = Vec::new();
        // Greedy vertical merge: bands of an identical tile run extend downward.
        let mut active: Vec<(usize, usize, usize)> = Vec::new();
        for y in 0..self.rows {
            let mut next: Vec<(usize, usize, usize)> = Vec::new();
            for (rx0, rx1) in row_runs(&self.set, y * self.cols, self.cols) {
                match active
                    .iter()
                    .position(|&(ax0, ax1, _)| ax0 == rx0 && ax1 == rx1)
                {
                    Some(pos) => next.push(active.remove(pos)),
                    None => next.push((rx0, rx1, y)),
                }
            }
            for &(x0, x1, sy) in &active {
                rects.push(tile_rect(x0, x1, sy, y, tile));
            }
            active = next;
        }
        for &(x0, x1, sy) in &active {
            rects.push(tile_rect(x0, x1, sy, self.rows, tile));
        }
        collapse(rects, union)
    }
}

const REGION_CAP: usize = 64;

fn collapse(rects: Vec<PsdRect>, union: PsdRect) -> Vec<PsdRect> {
    if rects.is_empty() {
        return vec![union];
    }
    let area = |r: &PsdRect| (r.width().max(0) as i64) * (r.height().max(0) as i64);
    let sum: i64 = rects.iter().map(area).sum();
    let union_area = area(&union);
    if rects.len() > REGION_CAP || union_area <= 0 || sum * 4 >= union_area * 3 {
        return vec![union];
    }
    rects
}

fn row_runs(set: &[bool], base: usize, cols: usize) -> Vec<(usize, usize)> {
    let mut runs = Vec::new();
    let mut x = 0;
    while x < cols {
        if !set[base + x] {
            x += 1;
            continue;
        }
        let start = x;
        while x < cols && set[base + x] {
            x += 1;
        }
        runs.push((start, x));
    }
    runs
}

fn tile_rect(x0: usize, x1: usize, y0: usize, y1: usize, tile: i32) -> PsdRect {
    PsdRect {
        top: y0 as i32 * tile,
        left: x0 as i32 * tile,
        bottom: y1 as i32 * tile,
        right: x1 as i32 * tile,
    }
}
/// Apply `set_visible_paths` and return the changed count plus the union of the
/// changed layers' bounded influence regions.
///
/// The second value is `None` when any changed layer is unbounded (a group, or
/// a channel-less/unmasked adjustment), which forces the caller's full
/// `recomposite` fallback. A union of `None` (nothing changed) is distinct: the
/// caller sees `changed == 0` and records nothing.
pub(super) fn set_visible_paths_union(
    doc: &mut Document,
    paths: &[&str],
    visible: bool,
) -> (usize, Option<PsdRect>) {
    let mut union: Option<PsdRect> = None;
    let mut unbounded = false;
    for path in paths {
        if let Some(layer) = pictura_render::resolve_path(doc, path) {
            if layer.visible != visible {
                match pictura_render::damage::influence(doc, path) {
                    Some(rect) => union = Some(union.map_or(rect, |u| u.union(rect))),
                    None => unbounded = true,
                }
            }
        }
    }
    let changed = pictura_render::set_visible_paths(doc, paths, visible);
    (changed, if unbounded { None } else { union })
}
/// Clamp `rect` to `width`×`height`.
///
/// Returns `(x0, y0, w, h)` in document pixels, or `None` when the intersection
/// is empty (zero or negative area).
pub(super) fn clamp_region(rect: PsdRect, width: u32, height: u32) -> Option<(i32, i32, u32, u32)> {
    let rect = rect.clip_to(width, height)?;
    Some((
        rect.left,
        rect.top,
        rect.width() as u32,
        rect.height() as u32,
    ))
}
/// The region to patch for the move-preview base, or `None` to fall back to a
/// full composite.
///
/// The authoritative composite must match the document (`cached_ok`); an empty
/// clamped rect also falls back. There is no area budget: the region is blitted
/// in C++ regardless of size.
pub(super) fn move_preview_region(
    rect: PsdRect,
    width: u32,
    height: u32,
    cached_ok: bool,
) -> Option<(i32, i32, u32, u32)> {
    if !cached_ok {
        return None;
    }
    clamp_region(rect, width, height)
}
