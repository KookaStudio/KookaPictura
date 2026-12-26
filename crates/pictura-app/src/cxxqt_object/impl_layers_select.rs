//! Select Similar / Select Linked, link sets, and Delete Hidden / Hide Layers.
//!
//! Link sets are transient session state (design D9): a `HashMap<path, set id>`
//! that is never serialized and that every structural bridge command clears via
//! [`PictureView::clear_link_sets`]. Select/Hide are view/visibility operations;
//! Delete Hidden is the only one that records history.

use std::collections::HashMap;

use super::edit::{structural_before, Edit};
use super::layer_codec::{list_of_strings, numeric_path, select_top_layer};
use super::qobject;
use super::state::PictureViewRust;
use crate::layer_target::LayerTarget;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};

pub(super) fn remap_path_after_delete(path: &str, deleted: &[String]) -> Option<String> {
    let mut old_parent = String::new();
    let mut remapped = Vec::new();
    for index in numeric_path(path)? {
        let old_path = if old_parent.is_empty() {
            index.to_string()
        } else {
            format!("{old_parent}/{index}")
        };
        if deleted.iter().any(|path| path == &old_path) {
            return None;
        }
        let removed_before = deleted
            .iter()
            .filter(|path| {
                let (parent, segment) = path
                    .rsplit_once('/')
                    .map_or((None, path.as_str()), |(parent, segment)| {
                        (Some(parent), segment)
                    });
                let same_parent = parent
                    == if old_parent.is_empty() {
                        None
                    } else {
                        Some(old_parent.as_str())
                    };
                same_parent
                    && segment
                        .parse::<usize>()
                        .ok()
                        .is_some_and(|deleted_index| deleted_index < index)
            })
            .count();
        remapped.push(index.saturating_sub(removed_before).to_string());
        old_parent = old_path;
    }
    Some(remapped.join("/"))
}

impl qobject::PictureView {
    /// Select the layer and every layer matching it: same node class,
    /// adjustment kind, and blend mode. Sets the document target (the layer the
    /// command ran on stays active) and notifies the view. No history and no
    /// recomposite.
    pub fn select_similar(mut self: Pin<&mut Self>, path: &QString) -> QStringList {
        let path = path.to_string();
        let (matched, target) = {
            let rust = self.rust();
            let Some(doc) = rust.session.doc.as_ref() else {
                return QStringList::default();
            };
            if pictura_render::resolve_path(doc, &path).is_none() {
                return QStringList::default();
            }
            // The engine matcher excludes the reference; the target adds it
            // back so the command's own layer stays selected and active.
            let matched = pictura_render::select_similar(doc, &path);
            let mut selected = matched.clone();
            if !selected.contains(&path) {
                selected.insert(0, path.clone());
            }
            let mut target = LayerTarget::default();
            target.select(selected, Some(path.clone()), Some(doc));
            (matched, target)
        };
        {
            let rust = &mut *self.as_mut().rust_mut();
            rust.set_layer_target(target.clone());
            rust.session.history.set_current_target(&target);
        }
        self.as_mut().changed();
        matched.into_iter().map(QString::from).collect()
    }

    /// Every member of the link set containing `path`, in panel order; empty
    /// when the layer is unlinked. A linked layer's set becomes the target
    /// with `path` active; an unlinked layer leaves the target unchanged. No
    /// history and no recomposite.
    pub fn select_linked(mut self: Pin<&mut Self>, path: &QString) -> QStringList {
        let path = path.to_string();
        let (members, target) = {
            let rust = self.rust();
            let Some(&id) = rust.session.link_sets.get(&path) else {
                return QStringList::default();
            };
            let Some(doc) = rust.session.doc.as_ref() else {
                return QStringList::default();
            };
            if pictura_render::resolve_path(doc, &path).is_none() {
                return QStringList::default();
            }
            let members: Vec<String> = pictura_render::flatten_rows(doc)
                .into_iter()
                .filter(|(candidate, _)| rust.session.link_sets.get(candidate) == Some(&id))
                .map(|(candidate, _)| candidate)
                .collect();
            let mut target = LayerTarget::default();
            target.select(members.clone(), Some(path.clone()), Some(doc));
            (members, target)
        };
        {
            let rust = &mut *self.as_mut().rust_mut();
            rust.set_layer_target(target.clone());
            rust.session.history.set_current_target(&target);
        }
        self.as_mut().changed();
        members.into_iter().map(QString::from).collect()
    }

    /// Link (`on`) or unlink the listed layers. Returns the number of listed
    /// paths whose membership changed. Linking joins every set the selection
    /// touches into one; unlinking drops a set once its last member leaves.
    pub fn link_layers(mut self: Pin<&mut Self>, paths: &QStringList, on: bool) -> i32 {
        let owned = list_of_strings(paths);
        let mut rust = self.as_mut().rust_mut();
        apply_link(&mut rust.session.link_sets, &owned, on)
    }

    /// Whether every listed path resolves to the same non-zero link set. False
    /// for an empty list, an unlinked path, or paths in different sets.
    pub fn linked_together(&self, paths: &QStringList) -> bool {
        let owned = list_of_strings(paths);
        if owned.is_empty() {
            return false;
        }
        let rust = self.rust();
        let mut id: Option<u32> = None;
        for path in &owned {
            let Some(&this) = rust.session.link_sets.get(path) else {
                return false;
            };
            match id {
                None => id = Some(this),
                Some(previous) if previous != this => return false,
                _ => {}
            }
        }
        id.is_some()
    }

    /// Hide the listed layers, recording one "Hide Layers" state when any
    /// changed. Returns the number of layers changed.
    pub fn hide_layers(mut self: Pin<&mut Self>, paths: &QStringList) -> i32 {
        self.as_mut()
            .batch_changed(paths, "Hide Layers", |doc, paths| {
                pictura_render::set_visible_paths(doc, paths, false)
            })
    }

    /// Delete every effectively hidden layer, recording one "Delete Hidden
    /// Layers" state only when at least one is removed. Returns the number
    /// removed.
    pub fn delete_hidden_layers(mut self: Pin<&mut Self>) -> i32 {
        let mut removed = 0;
        self.as_mut().edit("Delete Hidden Layers", |rust| {
            let hidden = {
                let Some(doc) = rust.session.doc.as_ref() else {
                    return Edit::None;
                };
                pictura_render::hidden_layer_paths(doc)
            };
            remap_links_after_delete(rust, &hidden);
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            let hidden_refs: Vec<&str> = hidden.iter().map(String::as_str).collect();
            let before = pictura_render::damage::influence_paths(doc, &hidden_refs);
            removed = pictura_render::delete_hidden_layers(doc);
            if removed == 0 {
                return Edit::None;
            }
            let target = {
                let mut target = rust.layer_target.clone();
                if let Some(doc) = rust.session.doc.as_ref() {
                    let selected: Vec<String> = target
                        .selected()
                        .iter()
                        .filter_map(|path| remap_path_after_delete(path, &hidden))
                        .collect();
                    let anchor = target
                        .anchor()
                        .and_then(|path| remap_path_after_delete(path, &hidden));
                    target.select(selected, anchor, Some(doc));
                }
                target
            };
            rust.set_layer_target(target);
            if rust.layer_target.is_empty() {
                select_top_layer(rust);
            }
            // Path-keyed view state cannot be remapped reliably after the
            // indices shift; clear it rather than leave it on another layer.
            rust.layers.set_edit_target(None);
            rust.layers.set_overlay(None);
            rust.layers.set_isolation(None);
            // The removed layers are hidden, but removing a hidden clipping
            // base releases its visible run; the pre-delete influence bounds
            // that change, or falls back to a full recomposite when needed.
            if rust.layers.solo().is_some() {
                rust.rebuild_mask_solo_source();
            }
            structural_before(before)
        });
        removed as i32
    }

    /// Drop the transient link map. Structural commands call this: paths are
    /// positional, so any tree edit invalidates them (design D9).
    pub(super) fn clear_link_sets(mut self: Pin<&mut Self>) {
        let rust = &mut *self.as_mut().rust_mut();
        rust.session.link_sets.clear();
        rust.session.link_remap = None;
    }
}

/// The next unused set id (ids only need to be unique within the session).
fn next_link_id(link_sets: &HashMap<String, u32>) -> u32 {
    link_sets.values().copied().max().unwrap_or(0) + 1
}

/// Link/unlink `paths` in place and report how many of them changed membership.
///
/// Linking picks the first existing set in the selection as the survivor and
/// folds every other set it touches into it (including members that are not in
/// `paths`); with no existing set it starts a fresh one. Unlinking just removes
/// entries, so an emptied set disappears with its last member.
fn apply_link(link_sets: &mut HashMap<String, u32>, paths: &[String], on: bool) -> i32 {
    if on {
        let existing: Vec<u32> = paths
            .iter()
            .filter_map(|path| link_sets.get(path).copied())
            .collect();
        let target = existing
            .first()
            .copied()
            .unwrap_or_else(|| next_link_id(link_sets));
        if existing.len() > 1 {
            for value in link_sets.values_mut() {
                if existing.contains(value) {
                    *value = target;
                }
            }
        }
        let original: Vec<Option<u32>> = paths
            .iter()
            .map(|path| link_sets.get(path).copied())
            .collect();
        for path in paths {
            link_sets.entry(path.clone()).or_insert(target);
        }
        paths
            .iter()
            .zip(original)
            .filter(|(path, before)| link_sets.get(*path).copied() != *before)
            .count() as i32
    } else {
        let mut changed = 0;
        for path in paths {
            if link_sets.remove(path).is_some() {
                changed += 1;
            }
        }
        // A link set is a relationship between two or more layers: an unlink
        // that severs the last partner leaves a single member, which is not
        // linked to anything, so drop it too.
        prune_singleton_links(link_sets);
        changed
    }
}

/// Drop every link set left with a single member.
fn prune_singleton_links(link_sets: &mut HashMap<String, u32>) {
    let mut counts: HashMap<u32, usize> = HashMap::new();
    for id in link_sets.values() {
        *counts.entry(*id).or_default() += 1;
    }
    link_sets.retain(|_, id| counts.get(id).copied().unwrap_or(0) >= 2);
}

/// The link sets with every path shifted for a node inserted at `inserted`.
/// A path at the insertion parent whose segment there is at or below the new
/// index moves down one; other parents are untouched. A set that loses all but
/// one member is dropped.
pub(super) fn remap_after_insert(
    link_sets: &HashMap<String, u32>,
    inserted: &str,
) -> HashMap<String, u32> {
    let segments: Vec<&str> = inserted.split('/').filter(|s| !s.is_empty()).collect();
    let Some((index, parent)) = segments.split_last() else {
        return link_sets.clone();
    };
    let Ok(index) = index.parse::<usize>() else {
        return link_sets.clone();
    };
    let depth = parent.len();
    let mut out = HashMap::with_capacity(link_sets.len());
    for (path, id) in link_sets {
        let mut path_segments: Vec<String> = path
            .split('/')
            .filter(|s| !s.is_empty())
            .map(str::to_string)
            .collect();
        let same_parent = path_segments.len() > depth
            && path_segments[..depth]
                .iter()
                .map(String::as_str)
                .eq(parent.iter().copied());
        if same_parent {
            if let Some(segment) = path_segments.get_mut(depth) {
                if let Ok(value) = segment.parse::<usize>() {
                    if value >= index {
                        *segment = (value + 1).to_string();
                    }
                }
            }
        }
        out.insert(path_segments.join("/"), *id);
    }
    prune_singleton_links(&mut out);
    out
}

/// The link sets with every path remapped after `deleted` nodes were removed;
/// a member that was deleted (or lived inside a deleted group) leaves its set.
pub(super) fn remap_after_delete(
    link_sets: &HashMap<String, u32>,
    deleted: &[String],
) -> HashMap<String, u32> {
    let mut out = HashMap::with_capacity(link_sets.len());
    for (path, id) in link_sets {
        if let Some(remapped) = remap_path_after_delete(path, deleted) {
            out.insert(remapped, *id);
        }
    }
    prune_singleton_links(&mut out);
    out
}

/// Stash the remapped link sets for the pending structural edit.
pub(super) fn remap_links_after_insert(rust: &mut PictureViewRust, inserted: &str) {
    let remapped = remap_after_insert(&rust.session.link_sets, inserted);
    rust.session.link_remap = Some(remapped);
}

/// Stash the remapped link sets for the pending structural edit.
pub(super) fn remap_links_after_delete(rust: &mut PictureViewRust, deleted: &[String]) {
    let remapped = remap_after_delete(&rust.session.link_sets, deleted);
    rust.session.link_remap = Some(remapped);
}

#[cfg(test)]
mod tests {
    use super::*;

    fn links(entries: &[(&str, u32)]) -> HashMap<String, u32> {
        entries
            .iter()
            .map(|(path, id)| ((*path).to_string(), *id))
            .collect()
    }

    fn paths(links: &HashMap<String, u32>) -> Vec<String> {
        let mut out: Vec<String> = links.keys().cloned().collect();
        out.sort();
        out
    }

    #[test]
    fn an_insertion_below_the_linked_layers_keeps_their_paths() {
        let links = links(&[("1", 1), ("2", 1)]);
        let remapped = remap_after_insert(&links, "3");
        assert_eq!(paths(&remapped), vec!["1", "2"]);
    }

    #[test]
    fn an_insertion_above_shifts_the_linked_paths() {
        let links = links(&[("1", 1), ("2", 1)]);
        let remapped = remap_after_insert(&links, "1");
        assert_eq!(paths(&remapped), vec!["2", "3"]);
        assert_eq!(remapped.values().copied().collect::<Vec<_>>(), vec![1, 1]);
    }

    #[test]
    fn a_nested_insertion_only_shifts_its_own_parent() {
        let links = links(&[("1/2", 1), ("1/3", 1), ("2/0", 2), ("2/1", 2)]);
        let remapped = remap_after_insert(&links, "1/2");
        assert_eq!(paths(&remapped), vec!["1/3", "1/4", "2/0", "2/1"]);
    }

    #[test]
    fn a_nested_insertion_in_another_parent_keeps_its_paths() {
        let links = links(&[("2/0", 1), ("2/1", 1)]);
        let remapped = remap_after_insert(&links, "1/0");
        assert_eq!(paths(&remapped), vec!["2/0", "2/1"]);
    }

    #[test]
    fn a_deletion_shifts_the_paths_below_it() {
        let links = links(&[("1", 1), ("2", 1)]);
        let remapped = remap_after_delete(&links, &["0".to_string()]);
        assert_eq!(paths(&remapped), vec!["0", "1"]);
    }

    #[test]
    fn deleting_a_linked_member_drops_the_set() {
        let links = links(&[("1", 1), ("2", 1)]);
        let remapped = remap_after_delete(&links, &["1".to_string()]);
        assert!(remapped.is_empty(), "a one-member set is not linked");
    }
}
