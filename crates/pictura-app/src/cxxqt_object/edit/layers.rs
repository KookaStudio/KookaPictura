//! Named pixel edits. Structural changes still need their own link policy.

use super::{Edit, PictureViewRust};
use pictura_core::{Document, PsdRect};
use pictura_render::damage;

#[derive(Clone, Debug, PartialEq, Eq)]
pub(in crate::cxxqt_object) struct LayerDamage {
    paths: Vec<String>,
    before: Option<Vec<PsdRect>>,
    kind: Change,
    notify: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Change {
    Layer,
    InPlace,
    Type,
    // Raster mask writes can change tiles outside the visible reach.
    Mask,
}

impl Change {
    fn reach(self, doc: &Document, paths: &[String]) -> Option<Vec<PsdRect>> {
        if paths.is_empty() {
            return None;
        }
        paths
            .iter()
            .map(|path| match self {
                Self::Type => damage::ink_influence(doc, path),
                Self::Layer => damage::influence(doc, path),
                Self::InPlace | Self::Mask => damage::in_place_influence(doc, path),
            })
            .collect()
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
        super::merge_rects(Change::Layer.reach(doc, paths)?)
    }

    pub(in crate::cxxqt_object) fn in_place(
        doc: &Document,
        paths: &[String],
        notify: bool,
    ) -> Self {
        match Change::InPlace.reach(doc, paths) {
            Some(rects) => {
                Self::regions_hinted(damage::merge_overlapping(rects), Vec::new(), notify)
            }
            None => Self::Full,
        }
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
        Change::InPlace.capture(doc, paths, notify)
    }

    /// A transform session also owns the untrimmed source rectangle, which
    /// may extend beyond the clipped influence of its members.
    pub(in crate::cxxqt_object) fn transform(
        doc: &Document,
        paths: Vec<String>,
        source: PsdRect,
    ) -> Self {
        let Some(mut old) = Change::InPlace.reach(doc, &paths) else {
            return Self::Full;
        };
        old.push(source);
        Self::Layers(LayerDamage {
            paths,
            before: Some(old),
            kind: Change::InPlace,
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
            // Styled filters report visible damage, which can exclude written tiles.
            Some(rect) => Self::regions_hinted(vec![rect], Vec::new(), notify),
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
        if matches!(change.kind, Change::Mask | Change::Type) && self.layers.solo().is_some() {
            return Edit::Full;
        }
        let mut rects = change.before.unwrap_or_default();
        rects.extend(after);
        let rects = damage::merge_overlapping(rects);
        if change.kind == Change::Type
            && (self.has_active_session()
                || self.session.pending_previews.any()
                || self.structural_is_full(&rects))
        {
            return Edit::Full;
        }
        // Display reach can omit off-canvas pixels, clipped tiles and earlier
        // preview writes. Only the display can use these bounds.
        Edit::regions_hinted(rects, Vec::new(), change.notify)
    }
}
