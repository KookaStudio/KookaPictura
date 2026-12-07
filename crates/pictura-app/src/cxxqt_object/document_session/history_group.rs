//! A history group: edits made while it is open record no state of their own,
//! and closing it records them as one state under the group's label. Stroke
//! Path drives a painting tool once per subpath, and each release would
//! otherwise record its own state.

use super::session::DocumentSession;
use crate::layer_target::LayerTarget;
use pictura_core::PsdRect;

pub(in crate::cxxqt_object) struct HistoryGroup {
    label: String,
    /// The last deferred capture's target; `None` until one is deferred.
    target: Option<LayerTarget>,
    /// The union of the deferred captures' hints; `None` once any capture had
    /// no hint, which makes the close compare every tile.
    hints: Option<Vec<PsdRect>>,
}

impl HistoryGroup {
    pub(super) fn defer(&mut self, target: &LayerTarget, hint: Option<&[PsdRect]>) {
        let full = self.target.is_some() && self.hints.is_none();
        self.target = Some(target.clone());
        self.hints = match (full, hint) {
            (false, Some(rects)) if !rects.is_empty() => {
                let mut hints = self.hints.take().unwrap_or_default();
                hints.extend_from_slice(rects);
                Some(hints)
            }
            _ => None,
        };
    }
}

impl DocumentSession {
    /// Open a group recorded as one `label` state. False while one is open.
    pub(in crate::cxxqt_object) fn begin_history_group(&mut self, label: &str) -> bool {
        if self.history_group.is_some() {
            return false;
        }
        self.history_group = Some(HistoryGroup {
            label: label.to_string(),
            target: None,
            hints: None,
        });
        true
    }

    /// Close the open group: one state under its label when anything was
    /// captured while it was open. Fade is dropped, as it would fade only the
    /// group's last edit. True when a state was recorded.
    pub(in crate::cxxqt_object) fn end_history_group(&mut self) -> bool {
        let Some(group) = self.history_group.take() else {
            return false;
        };
        let Some(target) = group.target else {
            return false;
        };
        self.fade = None;
        self.capture_with(&target, &group.label, false, group.hints.as_deref(), false)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cxxqt_object::tests::pixel_layer;
    use pictura_core::{BitDepth, ColorMode, Document, LayerStack};

    fn session() -> DocumentSession {
        let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = LayerStack::from_layers(vec![pixel_layer("px", 8, 8, (255, 0, 0))]);
        let mut session = DocumentSession::with_document(doc);
        session.record(&LayerTarget::only("0"), "Open");
        session
    }

    #[test]
    fn history_group_records_one_state() {
        let mut session = session();
        let target = LayerTarget::only("0");
        let before = session.history.count();
        assert!(session.begin_history_group("Stroke Path"));
        assert!(
            !session.begin_history_group("Nested"),
            "one group at a time"
        );
        let hint = [PsdRect {
            top: 0,
            left: 0,
            bottom: 2,
            right: 2,
        }];
        session.capture_live_without_bookkeeping(&target, "Brush Tool", Some(&hint));
        session.record(&target, "Pencil");
        assert_eq!(
            session.history.count(),
            before,
            "captures wait for the close"
        );
        assert!(session.dirty, "the edits still mark the document dirty");
        assert!(session.end_history_group());
        assert_eq!(session.history.count(), before + 1);
        assert_eq!(
            session.history.label(session.history.index()),
            "Stroke Path"
        );

        assert!(session.begin_history_group("Stroke Path"));
        assert!(
            !session.end_history_group(),
            "an empty group records nothing"
        );
        assert_eq!(session.history.count(), before + 1);
        assert!(!session.end_history_group(), "no group is open");
    }
}
