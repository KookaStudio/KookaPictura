//! Named pixel edits. Structural changes still need their own link policy.

use super::{Edit, PictureViewRust};
use pictura_core::{Document, PsdRect};
use pictura_render::damage;

#[derive(Clone, Debug, PartialEq, Eq)]
pub(in crate::cxxqt_object) struct LayerDamage {
    paths: Vec<String>,
    before: Option<PsdRect>,
    kind: Change,
    notify: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Change {
    Layer,
    Type,
    // Raster mask writes can change tiles outside the visible reach.
    Mask,
}

impl Change {
    fn reach(self, doc: &Document, paths: &[String]) -> Option<PsdRect> {
        let influence = |path: &String| match self {
            Self::Type => damage::ink_influence(doc, path),
            _ => damage::influence(doc, path),
        };
        let mut paths = paths.iter();
        let first = influence(paths.next()?)?;
        paths.try_fold(first, |rect, path| Some(rect.union(influence(path)?)))
    }

    fn capture(self, doc: &Document, paths: Vec<String>, notify: bool) -> Edit {
        let Some(before) = self.reach(doc, &paths) else {
            return Edit::Full;
        };
        Edit::Layers(LayerDamage {
            paths,
            before: Some(before),
            kind: self,
            notify,
        })
    }
}

impl Edit {
    pub(in crate::cxxqt_object) fn layer_union(
        doc: &Document,
        paths: &[String],
    ) -> Option<PsdRect> {
        Change::Layer.reach(doc, paths)
    }

    pub(in crate::cxxqt_object) fn layer(path: &str, notify: bool) -> Self {
        Self::layers(vec![path.to_owned()], notify)
    }

    pub(in crate::cxxqt_object) fn layers(paths: Vec<String>, notify: bool) -> Self {
        Self::Layers(LayerDamage {
            paths,
            before: None,
            kind: Change::Layer,
            notify,
        })
    }

    /// Save a changing extent before the mutation. The same paths must exist
    /// afterwards, so insertions and removals use structural edits instead.
    pub(in crate::cxxqt_object) fn changing_layers(
        doc: &Document,
        paths: Vec<String>,
        notify: bool,
    ) -> Self {
        Change::Layer.capture(doc, paths, notify)
    }

    /// A transform session also owns the untrimmed source rectangle, which
    /// may extend beyond the clipped influence of its members.
    pub(in crate::cxxqt_object) fn transform(
        doc: &Document,
        paths: Vec<String>,
        source: PsdRect,
    ) -> Self {
        let Some(old) = Self::layer_union(doc, &paths) else {
            return Self::Full;
        };
        Self::Layers(LayerDamage {
            paths,
            before: Some(old.union(source)),
            kind: Change::Layer,
            notify: false,
        })
    }

    pub(in crate::cxxqt_object) fn mask_change(doc: &Document, path: &str) -> Self {
        Change::Mask.capture(doc, vec![path.to_owned()], true)
    }

    pub(in crate::cxxqt_object) fn type_layers(doc: &Document, paths: Vec<String>) -> Self {
        if paths.is_empty() {
            return Self::Meta;
        }
        Change::Type.capture(doc, paths, true)
    }

    pub(in crate::cxxqt_object) fn region_or_full(rect: Option<PsdRect>, notify: bool) -> Self {
        match rect {
            Some(rect) => Self::regions(vec![rect], notify),
            None => Self::Full,
        }
    }
}

impl PictureViewRust {
    pub(in crate::cxxqt_object) fn type_change(&self, path: &str) -> Edit {
        self.session.doc.as_ref().map_or(Edit::None, |doc| {
            Edit::type_layers(doc, vec![path.to_owned()])
        })
    }

    pub(in crate::cxxqt_object) fn resolve_layers(&self, edit: Edit) -> Edit {
        let Edit::Layers(change) = edit else {
            return edit;
        };
        let Some(doc) = self.session.doc.as_ref() else {
            return Edit::None;
        };
        let Some(after) = change.kind.reach(doc, &change.paths) else {
            return Edit::Full;
        };
        let rect = change.before.map_or(after, |before| before.union(after));
        // A dialog can move the text several times before commit. An ink
        // bound for the final tick cannot limit the history scan.
        if change.kind == Change::Type
            && (self.has_active_session()
                || self.session.pending_previews.any()
                || self.layers.solo().is_some()
                || self.structural_is_full(&[rect]))
        {
            return Edit::Full;
        }
        match change.kind {
            Change::Layer => Edit::regions(vec![rect], change.notify),
            Change::Mask | Change::Type => {
                Edit::regions_hinted(vec![rect], Vec::new(), change.notify)
            }
        }
    }
}
