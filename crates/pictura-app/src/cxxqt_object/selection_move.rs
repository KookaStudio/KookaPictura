//! The Move tool's selection-drag state machine.
//!
//! A drag stores the origin plane plus the offset from it; the translated plane
//! is built once, on commit. Every consumer that needs the selection as it
//! looks during the drag goes through [`PictureViewRust::selection_bounds`] and
//! [`PictureViewRust::selection_coverage_at`], which apply the offset, so a
//! pointer move costs no plane allocation.

use pictura_core::PsdRect;

use super::document_session::SelectionMoveState;
use super::state::PictureViewRust;

impl super::state::PictureViewRust {
    /// The encoded committed outline, cached by the selection revision.
    /// View-only: never recorded or saved.
    pub(super) fn selection_contour_extents(&self) -> Vec<i32> {
        let Some(sel) = self.session.selection.as_ref() else {
            self.selection_cache.contour_cache.borrow_mut().take();
            return Vec::new();
        };
        let revision = self.session.selection_revision;
        {
            let cache = self.selection_cache.contour_cache.borrow();
            if let Some((cached, extents)) = cache.as_ref() {
                if *cached == revision {
                    return extents.clone();
                }
            }
        }
        // The bounds hold every covered pixel, so the outline lies inside them.
        let loops = self
            .selection_mask_bounds()
            .map(|bounds| pictura_select::contour_within(sel, 128, bounds))
            .unwrap_or_default();
        let mut out = Vec::new();
        for poly in &loops {
            out.push(poly.len() as i32);
            for p in poly {
                out.push(p[0]);
                out.push(p[1]);
            }
        }
        self.selection_cache
            .contour_computes
            .set(self.selection_cache.contour_computes.get() + 1);
        *self.selection_cache.contour_cache.borrow_mut() = Some((revision, out.clone()));
        out
    }
}

impl PictureViewRust {
    /// Capture the current selection as the drag origin. False without one.
    pub(super) fn begin_selection_move(&mut self) -> bool {
        if !self.quick_mask_content_allowed() {
            return false;
        }
        if !self.slot_allows(super::document_session::SessionKind::SelectionMove) {
            return false;
        }
        let Some(origin) = self.session.selection.clone() else {
            return false;
        };
        let state = SelectionMoveState {
            origin: Some(origin),
            delta: Some((0, 0)),
        };
        self.session.live.set_selection_move(state);
        true
    }

    /// Record the drag offset. False when no drag is active.
    pub(super) fn preview_selection_move(&mut self, dx: i32, dy: i32) -> bool {
        if !self.quick_mask_content_allowed() {
            return false;
        }
        if self.session.live.selection_move_origin().is_none() {
            return false;
        }
        self.session.live.set_selection_move_delta((dx, dy));
        true
    }

    /// Build the translated plane once and drop the drag. False when no drag is
    /// active or the offset is zero, in which case the origin stays in place.
    pub(super) fn commit_selection_move(&mut self) -> bool {
        let Some(state) = self.session.live.take_selection_move() else {
            return false;
        };
        let Some(origin) = state.origin else {
            return false;
        };
        let delta = state.delta.unwrap_or((0, 0));
        if delta == (0, 0) {
            return false;
        }
        self.session
            .set_selection_in_place(Some(origin.translate(delta.0, delta.1)));
        true
    }

    /// Drop the drag without touching the plane. False when no drag is active.
    pub(super) fn cancel_selection_move(&mut self) -> bool {
        self.session
            .live
            .take_selection_move()
            .is_some_and(|state| state.origin.is_some())
    }

    /// The selection's bounding box as it looks now: the origin's bounds
    /// translated by the drag offset and clipped to the canvas, or the cached
    /// mask bounds when no drag is active.
    pub(super) fn selection_bounds(&self) -> Option<PsdRect> {
        let sel = self.session.selection.as_ref()?;
        let bounds = self.selection_mask_bounds()?;
        let Some(&(dx, dy)) = self.session.live.selection_move_delta() else {
            return Some(bounds);
        };
        let (w, h) = (sel.width as i32, sel.height as i32);
        let moved = PsdRect {
            top: (bounds.top + dy).clamp(0, h),
            left: (bounds.left + dx).clamp(0, w),
            bottom: (bounds.bottom + dy).clamp(0, h),
            right: (bounds.right + dx).clamp(0, w),
        };
        (moved.right > moved.left && moved.bottom > moved.top).then_some(moved)
    }

    /// The selection mask's own bounds (no drag offset), scanned once per mask:
    /// a pointer move reads the Info panel's W/H from here.
    pub(super) fn selection_mask_bounds(&self) -> Option<PsdRect> {
        let sel = self.session.selection.as_ref()?;
        let key = (sel.data.ident(), sel.width);
        if let Some((cached, bounds)) = self.selection_cache.bounds_cache.get() {
            if cached == key {
                return bounds;
            }
        }
        let bounds = sel.bounds();
        self.selection_cache
            .bounds_computes
            .set(self.selection_cache.bounds_computes.get() + 1);
        self.selection_cache.bounds_cache.set(Some((key, bounds)));
        bounds
    }

    /// Record `bounds` as the current mask's bounds, from a builder that knows
    /// them, so [`Self::selection_mask_bounds`] need not scan the mask.
    pub(super) fn seed_selection_mask_bounds(&self, bounds: Option<PsdRect>) {
        if let Some(sel) = self.session.selection.as_ref() {
            self.selection_cache
                .bounds_cache
                .set(Some(((sel.data.ident(), sel.width), bounds)));
        }
    }

    /// The number of selected pixels, counted once per mask.
    pub(super) fn selection_pixel_count(&self) -> i32 {
        let Some(sel) = self.session.selection.as_ref() else {
            return 0;
        };
        let key = sel.data.ident();
        if let Some((cached, count)) = self.selection_cache.count_cache.get() {
            if cached == key {
                return count;
            }
        }
        // Every selected pixel lies in the bounds, which a lasso commit
        // already knows: count only them.
        // Tile by tile (#1214): a uniform tile counts without a read.
        let w = sel.width as usize;
        let count = self.selection_mask_bounds().map_or(0, |b| {
            let (xs, ys) = (
                b.left as usize..b.right as usize,
                b.top as usize..b.bottom as usize,
            );
            let mut count = 0usize;
            sel.data.for_each_tile(xs.clone(), ys.clone(), w, |tile| {
                let cols = xs.start.max(tile.x)..xs.end.min(tile.x + tile.w);
                let rows = ys.start.max(tile.y)..ys.end.min(tile.y + tile.h);
                match tile.uniform() {
                    Some(v) => count += usize::from(v > 0) * cols.len() * rows.len(),
                    None => {
                        for y in rows {
                            let row = tile.row(y - tile.y).unwrap_or(&[]);
                            let span = cols.start - tile.x..cols.end - tile.x;
                            count += row[span].iter().filter(|&&v| v > 0).count();
                        }
                    }
                }
            });
            count
        }) as i32;
        self.selection_cache.count_cache.set(Some((key, count)));
        count
    }

    /// Selection coverage at a document pixel, read through the drag offset.
    pub(super) fn selection_coverage_at(&self, x: i32, y: i32) -> u8 {
        let Some(sel) = self.session.selection.as_ref() else {
            return 0;
        };
        let (dx, dy) = self
            .session
            .live
            .selection_move_delta()
            .copied()
            .unwrap_or((0, 0));
        let (x, y) = (x - dx, y - dy);
        if x < 0 || y < 0 || x >= sel.width as i32 || y >= sel.height as i32 {
            return 0;
        }
        sel.data
            .sample(y as usize * sel.width as usize + x as usize)
            .unwrap_or(0)
    }
}

use super::state::MaskKey;
use std::cell::{Cell, RefCell};

#[derive(Default)]
pub(super) struct SelectionState {
    /// The encoded committed selection outline and the selection revision it
    /// was built for. `None` until the outline is first requested.
    contour_cache: RefCell<Option<(u64, Vec<i32>)>>,
    /// How many times the committed outline has been traced, for the cache test.
    contour_computes: Cell<u64>,
    /// The selection mask's own bounds by [`MaskKey`]: every write to the mask
    /// drops its ident.
    bounds_cache: Cell<Option<(MaskKey, Option<PsdRect>)>>,
    /// How many times the bounds were scanned, for the cache test.
    bounds_computes: Cell<u64>,
    /// The selected-pixel count, keyed by the mask's `Plane::ident`.
    count_cache: Cell<Option<(u64, i32)>>,
}

impl SelectionState {
    pub(super) fn reset_for_document(&mut self) {
        self.count_cache.set(None);
        self.bounds_cache.set(None);
        self.contour_cache.get_mut().take();
    }
    pub(super) fn bounds_computes(&self) -> u64 {
        self.bounds_computes.get()
    }
    pub(super) fn contour_computes(&self) -> u64 {
        self.contour_computes.get()
    }
    #[cfg(test)]
    pub(super) fn has_count(&self) -> bool {
        self.count_cache.get().is_some()
    }
    #[cfg(test)]
    pub(super) fn has_contour(&self) -> bool {
        self.contour_cache.borrow().is_some()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_select::Selection;

    /// A tiled `w × h` selection covering `x0..x1 × y0..y1`, written through
    /// the tile writer so it stays tiled (#1268).
    fn rect_selection(w: u32, h: u32, x0: u32, y0: u32, x1: u32, y1: u32) -> Selection {
        let mut sel = Selection::none(w, h);
        let (xs, ys) = (x0 as usize..x1 as usize, y0 as usize..y1 as usize);
        let full = vec![255u8; xs.len() * ys.len()];
        sel.data.write_rect_from(xs, ys, w as usize, &full);
        sel.data.settle();
        sel
    }

    fn view(selection: Selection) -> PictureViewRust {
        let mut view = PictureViewRust::default();
        view.session.selection = Some(selection);
        view
    }

    #[test]
    fn preview_keeps_the_origin_plane() {
        let origin = rect_selection(32, 32, 4, 4, 12, 12);
        let mut rust = view(origin.clone());
        assert!(rust.begin_selection_move());
        assert!(rust.preview_selection_move(3, 4));
        assert_eq!(rust.session.selection.as_ref(), Some(&origin));
        assert_eq!(rust.session.live.selection_move_delta(), Some(&(3, 4)));
    }

    #[test]
    fn coverage_follows_the_drag_offset() {
        let mut rust = view(rect_selection(32, 32, 4, 4, 12, 12));
        assert!(rust.begin_selection_move());
        assert_eq!(rust.selection_coverage_at(13, 8), 0);
        assert!(rust.preview_selection_move(3, 4));
        assert_eq!(rust.selection_coverage_at(13, 8), 255);
        assert_eq!(rust.selection_coverage_at(5, 5), 0);
        assert_eq!(rust.selection_coverage_at(7, 8), 255);
    }

    #[test]
    fn commit_materialises_the_translated_plane() {
        let origin = rect_selection(32, 32, 4, 4, 12, 12);
        let mut rust = view(origin.clone());
        assert!(rust.begin_selection_move());
        assert!(rust.preview_selection_move(3, 4));
        assert!(rust.commit_selection_move());
        assert_eq!(
            rust.session.selection.as_ref(),
            Some(&origin.translate(3, 4))
        );
        assert!(rust.session.live.selection_move_origin().is_none());
        assert!(rust.session.live.selection_move_delta().is_none());
    }

    /// A drag of a tiled selection reads and writes its tiles: the moved
    /// selection is tiled, nothing is materialized, and its bytes are the
    /// dense shift of the origin.
    #[test]
    fn selection_move_writes_stay_tiled() {
        let (w, h) = (600u32, 530u32);
        let origin = rect_selection(w, h, 40, 30, 570, 500);
        assert!(origin.data.is_tiled());
        let mut rust = view(origin.clone());
        let (dx, dy) = (37, -21);
        pictura_core::assert_no_materialization(|| {
            assert!(rust.begin_selection_move());
            assert!(rust.preview_selection_move(dx, dy));
            assert_eq!(rust.selection_coverage_at(100, 100), 255);
            assert!(rust.selection_bounds().is_some());
            assert!(rust.commit_selection_move());
        });
        let moved = rust.session.selection.as_ref().expect("a selection");
        assert!(moved.data.is_tiled());
        let source = origin.coverage_bytes();
        let mut want = vec![0u8; source.len()];
        for y in 0..h as i32 {
            for x in 0..w as i32 {
                let (sx, sy) = (x - dx, y - dy);
                if sx >= 0 && sy >= 0 && sx < w as i32 && sy < h as i32 {
                    want[(y * w as i32 + x) as usize] = source[(sy * w as i32 + sx) as usize];
                }
            }
        }
        assert_eq!(moved.coverage_bytes(), want);
    }

    #[test]
    fn a_zero_offset_commit_keeps_the_origin() {
        let origin = rect_selection(32, 32, 4, 4, 12, 12);
        let mut rust = view(origin.clone());
        assert!(rust.begin_selection_move());
        assert!(!rust.commit_selection_move());
        assert_eq!(rust.session.selection.as_ref(), Some(&origin));
        assert!(rust.session.live.selection_move_delta().is_none());
    }

    #[test]
    fn cancel_drops_the_drag_without_moving_the_plane() {
        let origin = rect_selection(32, 32, 4, 4, 12, 12);
        let mut rust = view(origin.clone());
        assert!(rust.begin_selection_move());
        assert!(rust.preview_selection_move(-6, 9));
        assert!(rust.cancel_selection_move());
        assert_eq!(rust.session.selection.as_ref(), Some(&origin));
        assert!(rust.session.live.selection_move_delta().is_none());
        assert_eq!(rust.selection_coverage_at(5, 5), 255);
    }

    #[test]
    fn selection_bounds_follow_the_drag_offset() {
        let mut rust = view(rect_selection(32, 32, 4, 4, 12, 12));
        let origin = rust.selection_bounds().expect("origin bounds");
        assert!(rust.begin_selection_move());
        assert!(rust.preview_selection_move(7, -2));
        let moved = rust.selection_bounds().expect("moved bounds");
        assert_eq!(
            moved,
            PsdRect {
                top: origin.top - 2,
                left: origin.left + 7,
                bottom: origin.bottom - 2,
                right: origin.right + 7,
            }
        );
        assert_eq!(
            moved,
            rust.session
                .selection
                .as_ref()
                .expect("plane")
                .translate(7, -2)
                .bounds()
                .expect("translated bounds")
        );
    }

    #[test]
    fn selection_bounds_and_count_follow_the_revision() {
        let mut rust = view(rect_selection(32, 32, 4, 4, 12, 12));
        let first = PsdRect {
            top: 4,
            left: 4,
            bottom: 12,
            right: 12,
        };
        for _ in 0..3 {
            assert_eq!(rust.selection_bounds(), Some(first));
            assert_eq!(rust.selection_pixel_count(), 64);
        }
        assert_eq!(rust.selection_cache.bounds_computes.get(), 1, "read once");

        rust.session
            .set_selection(Some(rect_selection(32, 32, 1, 2, 5, 9)));
        let replaced = PsdRect {
            top: 2,
            left: 1,
            bottom: 9,
            right: 5,
        };
        assert_eq!(rust.selection_bounds(), Some(replaced));
        assert_eq!(rust.selection_pixel_count(), 28);
        assert_eq!(rust.selection_cache.bounds_computes.get(), 2);

        let written = rust.session.selection.as_mut().expect("selection");
        written.data.write_rect_from(0..1, 0..1, 32, &[255]);
        rust.session.touch_selection();
        assert_eq!(
            rust.selection_bounds(),
            Some(PsdRect {
                top: 0,
                left: 0,
                ..replaced
            }),
            "an in-place write rescans"
        );
        assert_eq!(rust.selection_pixel_count(), 29);
        assert_eq!(rust.selection_cache.bounds_computes.get(), 3);

        assert!(rust.begin_selection_move());
        assert!(rust.preview_selection_move(3, 2));
        assert_eq!(
            rust.selection_bounds(),
            Some(PsdRect {
                top: 2,
                left: 3,
                bottom: 11,
                right: 8,
            }),
            "the preview offsets the cached bounds"
        );
        assert_eq!(rust.selection_cache.bounds_computes.get(), 3);
        assert!(rust.cancel_selection_move());

        rust.session.set_selection(None);
        assert_eq!(rust.selection_bounds(), None);
        assert_eq!(rust.selection_pixel_count(), 0);
    }

    #[test]
    fn selection_bounds_clip_at_the_canvas_edge() {
        let mut rust = view(rect_selection(32, 32, 24, 24, 32, 32));
        assert!(rust.begin_selection_move());
        assert!(rust.preview_selection_move(10, 10));
        assert_eq!(rust.selection_bounds(), None, "fully off the canvas");
        assert!(rust.preview_selection_move(4, 4));
        assert_eq!(
            rust.selection_bounds(),
            Some(PsdRect {
                top: 28,
                left: 28,
                bottom: 32,
                right: 32
            })
        );
    }
}
