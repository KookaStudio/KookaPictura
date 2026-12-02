use super::*;
use pictura_paint::stamp::layer_surface;

impl History {
    pub fn brush_source(&self) -> BrushSource {
        self.brush_source
    }

    /// Point the History Brush at state or snapshot `source`; false (and no
    /// change) when it does not exist.
    pub fn set_brush_source(&mut self, source: BrushSource) -> bool {
        self.revision = self.revision.wrapping_add(1);
        let exists = match source {
            BrushSource::Oldest => true,
            BrushSource::State(i) => i < self.states.len(),
            BrushSource::Snapshot(i) => i < self.snapshots.len(),
            BrushSource::Pinned => false,
        };
        if exists {
            self.brush_source = source;
            self.set_pinned(None);
            self.pinned_id = None;
        }
        exists
    }

    /// The snapshot the History Brush paints from.
    pub fn brush_source_doc(&self) -> Option<Snapshot> {
        match self.brush_source {
            BrushSource::Oldest => Some(self.materialize(0)),
            BrushSource::State(i) => (i < self.states.len()).then(|| self.materialize(i)),
            BrushSource::Snapshot(i) => self.snapshots.get(i).map(|s| s.snapshot.clone()),
            BrushSource::Pinned => self.pinned.clone(),
        }
    }

    /// The id of the state or snapshot the brush reads, if it still exists.
    pub(crate) fn brush_source_key(&self) -> Option<u64> {
        match self.brush_source {
            BrushSource::Oldest => self.states.first().map(|entry| entry.id),
            BrushSource::State(i) => self.states.get(i).map(|entry| entry.id),
            BrushSource::Snapshot(i) => self.snapshots.get(i).map(|snapshot| snapshot.id),
            BrushSource::Pinned => self.pinned_id,
        }
    }

    /// The layer source surface for the brush's current source and `path`,
    /// reused until the source or path changes.
    pub(crate) fn brush_source_surface(&self, path: &str) -> Option<Arc<RgbaImage>> {
        let id = self.brush_source_key()?;
        let cached = self.brush_cache.borrow().as_ref().and_then(|(key, image)| {
            (key.0 == id && key.1.as_str() == path).then(|| Arc::clone(image))
        });
        if let Some(image) = cached {
            return Some(image);
        }
        let past = self.brush_source_doc()?;
        let image = Arc::new(layer_surface(&past.doc, path)?);
        *self.brush_cache.borrow_mut() = Some(((id, path.to_string()), Arc::clone(&image)));
        Some(image)
    }

    pub(super) fn pin_source(&mut self) {
        if matches!(self.brush_source, BrushSource::Pinned) {
            return;
        }
        let id = self.brush_source_key();
        let snapshot = match self.brush_source {
            BrushSource::Oldest => Some(self.materialize(0)),
            BrushSource::State(i) => (i < self.states.len()).then(|| self.materialize(i)),
            BrushSource::Snapshot(i) => self.snapshots.get(i).map(|s| s.snapshot.clone()),
            BrushSource::Pinned => None,
        };
        self.set_pinned(snapshot);
        self.pinned_id = id;
        self.brush_source = BrushSource::Pinned;
    }
}
