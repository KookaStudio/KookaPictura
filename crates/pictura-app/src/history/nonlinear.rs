//! Non-linear capture and state materialization. Non-linear history appends a
//! new state after the last one instead of truncating the states after the
//! cursor, so a branch capture is stored as a full anchor.

use super::planes::{doc_allocations, stamp_agreed, tile_planes};
use super::{Entry, History, Snapshot, Stored};
use crate::layer_target::LayerTarget;
use pictura_core::memory::Side;
use pictura_core::Document;
use pictura_select::Selection;

pub(super) fn census_adjust(
    census: &mut pictura_core::memory::TileCensus,
    side: Side,
    allocations: Vec<(usize, usize)>,
    add: bool,
) {
    let job = pictura_core::job::current();
    for (i, chunk) in allocations.chunks(256).enumerate() {
        if job.as_ref().is_some_and(|job| {
            (i > 0 && super::planes::history_cancelled(job, "history-census")) || job.cancelled()
        }) {
            return;
        }
        if add {
            census.add_all(side, chunk.iter().copied());
        } else {
            census.remove_all(side, chunk.iter().copied());
        }
    }
}

impl History {
    /// Append a non-linear capture as a full anchor after the last state,
    /// preserving the states after the cursor. The cursor state is stored into
    /// its segment anchor first, because `current` moves to the new state.
    ///
    /// ponytail: a non-linear branch capture keeps a whole document; the
    /// linear path stays delta-based (#1215's tiling).
    pub(super) fn append_non_linear(
        &mut self,
        doc: &mut Document,
        selection: &Option<Selection>,
        target: &LayerTarget,
        label: &str,
    ) {
        let cur = self
            .current
            .take()
            .expect("current state is always materialized");
        self.fill_anchor(cur);
        let target_before = self.current_target.clone();
        self.current_target = target.clone();
        tile_planes(doc);
        if pictura_core::job::current().is_some_and(|job| job.cancelled()) {
            return;
        }
        let mut current = doc.clone();
        let stored_snapshot = Snapshot {
            doc: doc.clone(),
            selection: selection.clone(),
            quick_mask: None,
        };
        census_adjust(
            &mut self.census,
            Side::Kept,
            doc_allocations(&stored_snapshot.doc),
            true,
        );
        if pictura_core::job::current().is_some_and(|job| job.cancelled()) {
            return;
        }
        let stored = Stored::Full(stored_snapshot);
        stamp_agreed(&mut current, doc);
        census_adjust(
            &mut self.census,
            Side::Live,
            doc_allocations(&current),
            true,
        );
        self.current = Some(Snapshot {
            doc: current,
            selection: selection.clone(),
            quick_mask: None,
        });
        let (history_marker, history_value) = self.history_marker();
        let id = self.next_id;
        self.next_id = self.next_id.wrapping_add(1);
        self.states.push(Entry {
            id,
            label: label.to_string(),
            stored,
            target_before,
            target_after: target.clone(),
            history_marker,
            history_value,
        });
        self.cursor = self.states.len() - 1;
        self.enforce_depth();
        if pictura_core::job::current().is_some_and(|job| job.cancelled()) {
            return;
        }
        self.enforce_byte_cap();
    }

    pub(super) fn truncate_states_cancellable(
        &mut self,
        len: usize,
        job: &std::sync::Arc<pictura_core::job::JobProgress>,
    ) -> bool {
        let len = len.min(self.states.len());
        let mut removed = 0usize;
        while self.states.len() > len {
            if (removed > 0 && super::planes::history_cancelled(job, "history-truncate"))
                || job.cancelled()
            {
                return false;
            }
            let entry = self.states.pop().expect("state exists");
            census_adjust(
                &mut self.census,
                Side::Kept,
                super::stored_allocations(&entry.stored),
                false,
            );
            removed += 1;
        }
        !job.cancelled()
    }

    /// Retained state `i` materialized without moving the cursor or touching
    /// the live document, or `None` when out of range.
    pub fn state_snapshot(&self, i: usize) -> Option<Snapshot> {
        (i < self.states.len()).then(|| self.materialize(i))
    }

    /// Whether a new capture after stepping back appends instead of
    /// discarding the later states.
    pub fn set_non_linear(&mut self, on: bool) {
        self.non_linear = on;
    }
}
