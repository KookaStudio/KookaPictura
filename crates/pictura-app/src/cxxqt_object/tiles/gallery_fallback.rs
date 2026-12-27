use pictura_core::PsdRect;
use pictura_render::{PyramidLevel, TileSource};

use super::PictureViewRust;

// The Gallery only borrows a bounded crop of already rendered display pixels.
const MAX_SIDE: i32 = 512;

impl PictureViewRust {
    pub(in crate::cxxqt_object) fn ready_gallery_crop(
        &self,
        rect: PsdRect,
    ) -> Option<(PyramidLevel, f64)> {
        if self.filters.editing().is_some()
            || self.has_active_session()
            || self.session.pending_previews.any()
            || self.display_preview_active()
            || self.mask_solo_active()
            || self.document_job_pending()
        {
            return None;
        }
        let doc = self.session.doc.as_ref()?;
        let region = rect.clip_to(doc.width, doc.height)?;
        let mut cache = self.frame.cache.borrow_mut();
        if !cache.fits(doc.width, doc.height) {
            return None;
        }
        for level in 0..cache.level_count() {
            let step = 1u32 << level;
            let crop = PsdRect {
                top: region.top >> level,
                left: region.left >> level,
                bottom: (region.bottom as u32).div_ceil(step) as i32,
                right: (region.right as u32).div_ceil(step) as i32,
            };
            if crop.width() > MAX_SIDE || crop.height() > MAX_SIDE {
                continue;
            }
            let source = TileSource::Composite;
            let keys = cache.keys_in(source, level, crop);
            if !keys.is_empty() && keys.iter().all(|&key| cache.contains(key)) {
                let (pixels, missing) = cache.crop(source, level, crop);
                debug_assert!(missing.is_empty());
                return Some((pixels, 1.0 / f64::from(step)));
            }
        }
        None
    }
}

#[cfg(test)]
mod tests {
    use std::sync::Arc;

    use pictura_core::{BitDepth, ColorMode, Document};

    use super::*;
    use crate::cxxqt_object::document_session::{
        DocumentSession, FilterPreview, PreviewBaseline, PreviewSource,
    };

    #[test]
    fn gallery_ready_crop_refuses_missing_stale_and_transient_tiles() {
        let doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
        let mut view = PictureViewRust {
            session: DocumentSession::with_document(doc),
            ..Default::default()
        };
        let rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        };
        view.fit_tiles();
        let source = TileSource::Composite;
        let key = view.frame.cache.borrow().keys_in(source, 0, rect)[0];
        let refuses_without_building = |view: &PictureViewRust| {
            let stats = view.frame.cache.borrow().stats();
            assert!(view.ready_gallery_crop(rect).is_none());
            assert_eq!(view.frame.cache.borrow().stats(), stats);
            assert!(view.tiles.wanted.borrow().is_empty());
            assert!(!view.tiles.in_flight.get());
        };

        refuses_without_building(&view);
        let pixels: Arc<[u8]> = vec![255; 8 * 8 * 4].into();
        view.frame.cache.borrow_mut().insert(key, pixels.clone());
        let (crop, scale) = view.ready_gallery_crop(rect).expect("current crop");
        assert_eq!(scale, 1.0);
        assert_eq!((crop.width(), crop.height()), (8, 8));
        view.frame.cache.borrow_mut().damage(source, rect);
        refuses_without_building(&view);

        view.frame.cache.borrow_mut().insert(key, pixels);
        view.session.live.set_filter_preview(FilterPreview {
            layer_path: "0".into(),
            baseline: PreviewBaseline::Section {
                layer_rect: rect,
                rect,
                planes: Vec::new(),
                whole: std::sync::OnceLock::new(),
            },
            rect,
            source: PreviewSource::Filter,
        });
        refuses_without_building(&view);
    }
}
