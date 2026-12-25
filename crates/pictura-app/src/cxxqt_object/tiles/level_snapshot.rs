use super::*;

/// A worker-built snapshot of one whole composite level. Missing tiles fold
/// from the cache snapshot without touching the live tile cache.
pub(in crate::cxxqt_object) struct LevelSnapshotJob {
    level: u32,
    whole: PsdRect,
    job: TileJob,
}

impl LevelSnapshotJob {
    pub(in crate::cxxqt_object) fn build(mut self) -> Option<PyramidLevel> {
        for (key, data) in self.job.build() {
            self.job.local.insert(key, data);
        }
        let (crop, missing) =
            self.job
                .local
                .crop(TileSource::Composite, self.level as usize, self.whole);
        missing.is_empty().then_some(crop)
    }
}

impl PictureViewRust {
    /// A job that folds the missing tiles of `level` from the cache snapshot
    /// on a worker, then returns the whole level. `None` past the last level.
    pub(in crate::cxxqt_object) fn level_snapshot_job(
        &self,
        level: u32,
    ) -> Option<LevelSnapshotJob> {
        self.fit_tiles();
        let level = level as usize;
        let (w, h) = {
            let cache = self.tiles.cache.borrow();
            if level >= cache.level_count() {
                return None;
            }
            cache.level_size(level)
        };
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: h as i32,
            right: w as i32,
        };
        let doc = self.session.doc.snapshot()?;
        let cache = self.tiles.cache.borrow();
        let has_source = (0..level).any(|finer| {
            let (fw, fh) = cache.level_size(finer);
            let finer_whole = PsdRect {
                top: 0,
                left: 0,
                bottom: fh as i32,
                right: fw as i32,
            };
            let finer_keys = cache.keys_in(TileSource::Composite, finer, finer_whole);
            !finer_keys.is_empty() && finer_keys.iter().all(|key| cache.contains(*key))
        });
        if !has_source {
            return None;
        }
        let keys: Vec<TileKey> = cache
            .keys_in(TileSource::Composite, level, whole)
            .into_iter()
            .filter(|key| !cache.contains(*key))
            .collect();
        if keys.is_empty() {
            return None;
        }
        let ticket = cache.ticket();
        let local = cache.snapshot(level + 1);
        drop(cache);
        let job = TileJob {
            doc,
            mask: self.solo_mask(),
            painting: self.painting(),
            preview: self.tiles.preview.borrow().clone(),
            hdr: self.hdr_preview_options(),
            hdr_merged: self.native_pixels.merged() && !self.display_preview_active(),
            ticket,
            local,
            keys,
            backdrop: None,
        };
        Some(LevelSnapshotJob {
            level: level as u32,
            whole,
            job,
        })
    }
}
