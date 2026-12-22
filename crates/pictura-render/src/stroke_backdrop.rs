//! The composite below a painted root layer, kept in document blocks across
//! the refreshes of a stroke, so a brush frame composites only the painted
//! layer and the layers above it (#1944).
//!
//! A full-canvas layer with several effects costs its whole effect build under
//! every dab when its passes are too large for the layer-source cache. Nothing
//! below the painted layer changes while the stroke is live, so its composite
//! is cached once per block. The frame is byte-identical to the plain region
//! composite: the blocks are the render session's prefix composite, and the
//! suffix is composited over them as its level-0 preview does.

use std::collections::{HashMap, VecDeque};

use pictura_core::{Document, PixelBuffer, PsdRect};

use crate::composite::{Canvas, Px};
use crate::composite_knockout::composite_layers_range;
use crate::composite_plan::CompositePlan;
use crate::render_session::{prefix_digest, resume_index};

/// The side of a cached block, in document pixels. A stroke's first pass
/// builds whole blocks: 512 px stalled a frame up to 36 ms on a nine-effect
/// layer, 256 px about 11 ms, and the missing blocks of a frame build in one
/// pass so the effect reach is paid once per frame.
pub const BACKDROP_BLOCK: i32 = 256;
/// The budget until the app sets one from Memory Usage.
pub const DEFAULT_BACKDROP_BUDGET: usize = 256 * 1024 * 1024;

const PX_BYTES: usize = std::mem::size_of::<Px>();

struct Block {
    rect: PsdRect,
    px: Vec<Px>,
}

/// One view's stroke backdrop. Each request names the painted root layer it
/// resumes at; the blocks stay resident between requests and strokes, and the
/// prefix digest discards them as soon as anything below changes.
pub struct StrokeBackdrop {
    digest: Option<(usize, u64)>,
    blocks: HashMap<(i32, i32), Block>,
    /// Block keys, least recently used first.
    order: VecDeque<(i32, i32)>,
    bytes: usize,
    budget: usize,
    builds: u64,
    hits: u64,
}

impl Default for StrokeBackdrop {
    fn default() -> Self {
        Self::with_budget(DEFAULT_BACKDROP_BUDGET)
    }
}

impl StrokeBackdrop {
    pub fn with_budget(budget: usize) -> Self {
        Self {
            digest: None,
            blocks: HashMap::new(),
            order: VecDeque::new(),
            bytes: 0,
            budget,
            builds: 0,
            hits: 0,
        }
    }

    /// Change the byte budget, evicting down to it.
    pub fn set_budget(&mut self, budget: usize) {
        self.budget = budget;
        self.evict_to(budget, &[]);
    }

    pub fn budget(&self) -> usize {
        self.budget
    }

    /// Drop every block.
    pub fn clear(&mut self) {
        self.blocks.clear();
        self.order.clear();
        self.bytes = 0;
        self.digest = None;
    }

    /// Blocks composited since the backdrop was made.
    pub fn block_builds(&self) -> u64 {
        self.builds
    }

    /// Blocks served from the cache since the backdrop was made.
    pub fn block_hits(&self) -> u64 {
        self.hits
    }

    pub fn resident_bytes(&self) -> usize {
        self.bytes
    }

    /// The straight RGBA composite of `rect` with the layers below root
    /// layer `k` taken from the blocks, byte-identical to the plain region
    /// composite (`composite_region`), or `None` when the backdrop cannot
    /// serve it: an unsupported resume (bottom, clipped, or a non-8-bit RGB
    /// document), a rectangle that is the whole document or leaves it, or more
    /// blocks than the budget.
    pub fn composite_region(
        &mut self,
        doc: &Document,
        k: usize,
        rect: PsdRect,
    ) -> Option<PixelBuffer> {
        if k == 0 {
            return None;
        }
        resume_index(doc, &k.to_string())?;
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height.min(i32::MAX as u32) as i32,
            right: doc.width.min(i32::MAX as u32) as i32,
        };
        if rect == whole || rect.is_empty() || rect.intersect(whole) != Some(rect) {
            return None;
        }
        let keys = block_keys(rect);
        let needed: usize = keys
            .iter()
            .map(|&key| area(block_rect(key, whole)) * PX_BYTES)
            .sum();
        if needed > self.budget {
            return None;
        }
        let digest = prefix_digest(doc, k, 0, whole);
        if self.digest != Some((k, digest)) {
            self.clear();
            self.digest = Some((k, digest));
        }
        self.build_missing(doc, k, whole, &keys);
        let mut canvas = Canvas::new_region(
            rect.left,
            rect.top,
            rect.width() as usize,
            rect.height() as usize,
        );
        canvas.clip = rect;
        canvas.effect_region = Some(rect);
        for key in &keys {
            let block = self.blocks.get(key)?;
            copy_block(&mut canvas, block, rect);
        }
        self.touch(&keys);
        let plan = CompositePlan::build_suffix(doc, rect, Some(rect), k);
        composite_layers_range(&mut canvas, doc, &plan, k, doc.layers.len());
        Some(canvas.into_pixel_buffer())
    }

    /// Composite every missing block of `keys` in one prefix pass over their
    /// bounding rectangle, so the frame pays one effect reach, not one per
    /// block.
    fn build_missing(&mut self, doc: &Document, k: usize, whole: PsdRect, keys: &[(i32, i32)]) {
        let missing: Vec<(i32, i32)> = keys
            .iter()
            .copied()
            .filter(|key| !self.blocks.contains_key(key))
            .collect();
        self.hits += (keys.len() - missing.len()) as u64;
        let Some(bounds) = missing
            .iter()
            .map(|&key| block_rect(key, whole))
            .reduce(PsdRect::union)
        else {
            return;
        };
        let mut canvas = Canvas::new_region(
            bounds.left,
            bounds.top,
            bounds.width() as usize,
            bounds.height() as usize,
        );
        canvas.clip = bounds;
        canvas.effect_region = Some(bounds);
        let plan = CompositePlan::build_prefix(doc, bounds, Some(bounds), k);
        composite_layers_range(&mut canvas, doc, &plan, 0, k);
        let incoming: usize = missing
            .iter()
            .map(|&key| area(block_rect(key, whole)) * PX_BYTES)
            .sum();
        self.evict_to(self.budget.saturating_sub(incoming), keys);
        for key in missing {
            let rect = block_rect(key, whole);
            let block = slice_block(&canvas, rect);
            self.bytes += block.px.len() * PX_BYTES;
            self.blocks.insert(key, block);
            self.order.push_back(key);
            self.builds += 1;
        }
    }

    /// Evict least-recently-used blocks outside `keep` until at most `limit`
    /// bytes stay resident.
    fn evict_to(&mut self, limit: usize, keep: &[(i32, i32)]) {
        let mut kept = VecDeque::new();
        while self.bytes > limit {
            let Some(key) = self.order.pop_front() else {
                break;
            };
            if keep.contains(&key) {
                kept.push_back(key);
                continue;
            }
            if let Some(block) = self.blocks.remove(&key) {
                self.bytes = self.bytes.saturating_sub(block.px.len() * PX_BYTES);
            }
        }
        while let Some(key) = kept.pop_back() {
            self.order.push_front(key);
        }
    }

    fn touch(&mut self, keys: &[(i32, i32)]) {
        self.order.retain(|key| !keys.contains(key));
        self.order.extend(keys.iter().copied());
    }
}

fn block_keys(rect: PsdRect) -> Vec<(i32, i32)> {
    let (bx0, by0) = (
        rect.left.div_euclid(BACKDROP_BLOCK),
        rect.top.div_euclid(BACKDROP_BLOCK),
    );
    let (bx1, by1) = (
        (rect.right - 1).div_euclid(BACKDROP_BLOCK),
        (rect.bottom - 1).div_euclid(BACKDROP_BLOCK),
    );
    (by0..=by1)
        .flat_map(|by| (bx0..=bx1).map(move |bx| (bx, by)))
        .collect()
}

fn block_rect((bx, by): (i32, i32), whole: PsdRect) -> PsdRect {
    PsdRect {
        top: by * BACKDROP_BLOCK,
        left: bx * BACKDROP_BLOCK,
        bottom: ((by + 1) * BACKDROP_BLOCK).min(whole.bottom),
        right: ((bx + 1) * BACKDROP_BLOCK).min(whole.right),
    }
}

fn area(rect: PsdRect) -> usize {
    rect.width().max(0) as usize * rect.height().max(0) as usize
}

fn slice_block(canvas: &Canvas, rect: PsdRect) -> Block {
    let w = rect.width() as usize;
    let mut px = Vec::with_capacity(area(rect));
    for y in rect.top..rect.bottom {
        let start = canvas.idx(rect.left as usize, y as usize);
        px.extend_from_slice(&canvas.px[start..start + w]);
    }
    Block { rect, px }
}

fn copy_block(canvas: &mut Canvas, block: &Block, rect: PsdRect) {
    let Some(part) = block.rect.intersect(rect) else {
        return;
    };
    let bw = block.rect.width() as usize;
    let w = part.width() as usize;
    for y in part.top..part.bottom {
        let src = (y - block.rect.top) as usize * bw + (part.left - block.rect.left) as usize;
        let dst = canvas.idx(part.left as usize, y as usize);
        canvas.px[dst..dst + w].copy_from_slice(&block.px[src..src + w]);
    }
}

#[cfg(test)]
#[path = "stroke_backdrop_tests.rs"]
mod tests;
