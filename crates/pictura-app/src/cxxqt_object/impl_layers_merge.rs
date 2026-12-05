//! Merge and flatten bridge commands. Engine: `pictura_render::merge_scope` /
//! `flatten`; each successful command recomposites then records one undo state,
//! and every refusal records nothing. Merge commands return the merged path
//! (empty on refusal); flatten returns the replaced count.

use super::helpers::*;
use super::qobject;
use crate::cxxqt_object::edit::{structural_before, Edit};
use crate::cxxqt_object::impl_core::{JobBar, Outcome};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_core::ColorLabel;

/// A merge scope that owns its paths, so a job can carry it to a worker.
enum OwnedScope {
    Down(String),
    Selected(Vec<String>),
    Visible(String),
    ClippingMask(String),
}

impl OwnedScope {
    fn scope(&self) -> pictura_render::MergeScope<'_> {
        match self {
            Self::Down(path) => pictura_render::MergeScope::Down(path),
            Self::Selected(paths) => pictura_render::MergeScope::Selected(paths),
            Self::Visible(path) => pictura_render::MergeScope::Visible(path),
            Self::ClippingMask(path) => pictura_render::MergeScope::ClippingMask(path),
        }
    }
}

/// The pre-merge paths whose pixels the scope can change. `None` keeps the
/// full recomposite (Merge Visible, an unresolvable path, or a refusal).
fn merge_scope_paths(
    doc: &pictura_core::Document,
    scope: &pictura_render::MergeScope<'_>,
) -> Option<Vec<String>> {
    match scope {
        pictura_render::MergeScope::Down(path) => {
            let parent = pictura_render::parent_path(path).unwrap_or("").to_string();
            let index: usize = path.rsplit('/').next()?.parse().ok()?;
            if index == 0 {
                return None;
            }
            Some(vec![(*path).to_string(), join_path(&parent, index - 1)])
        }
        pictura_render::MergeScope::Selected(paths) => Some(paths.to_vec()),
        pictura_render::MergeScope::ClippingMask(path) => {
            let parent = pictura_render::parent_path(path).unwrap_or("").to_string();
            let index: usize = path.rsplit('/').next()?.parse().ok()?;
            let siblings: &[pictura_core::Layer] = if parent.is_empty() {
                &doc.layers
            } else {
                pictura_render::resolve_path(doc, &parent)?.children()
            };
            let base = (0..=index)
                .rev()
                .find(|&i| siblings.get(i).is_some_and(|layer| !layer.clipping))?;
            Some(vec![join_path(&parent, base)])
        }
        pictura_render::MergeScope::Visible(_) => None,
    }
}

impl qobject::PictureView {
    /// Run the context-sensitive Merge Down, Merge Layers, or Merge Shapes command. Returns the merged node's
    /// path, empty on refusal.
    pub fn merge_layers(mut self: Pin<&mut Self>, paths: &QStringList) -> QString {
        let mut owned = list_of_strings(paths);
        let (scope, label) = if owned.len() == 1 {
            (OwnedScope::Down(owned.remove(0)), "Merge Down")
        } else {
            let shape_selection = owned.len() > 1
                && self.rust().session.doc.as_ref().is_some_and(|doc| {
                    owned.iter().all(|path| {
                        pictura_render::resolve_path(doc, path)
                            .is_some_and(pictura_render::is_shape_layer)
                    })
                });
            (
                OwnedScope::Selected(owned),
                if shape_selection {
                    "Merge Shapes"
                } else {
                    "Merge Layers"
                },
            )
        };
        self.as_mut()
            .merge_scope_changed(scope, label)
            .map_or_else(QString::default, |outcome| {
                QString::from(outcome.path.as_str())
            })
    }

    /// Whether [`merge_layers`] would apply to `paths`, without mutating the
    /// document or recording history. The UI gates the menu item on it.
    ///
    /// [`merge_layers`]: qobject::PictureView::merge_layers
    pub fn can_merge_layers(&self, paths: &QStringList) -> bool {
        let owned = list_of_strings(paths);
        if owned.is_empty() {
            return false;
        }
        let Some(doc) = self.rust().session.doc.as_ref() else {
            return false;
        };
        let scope = if owned.len() == 1 {
            pictura_render::MergeScope::Down(&owned[0])
        } else {
            pictura_render::MergeScope::Selected(&owned)
        };
        pictura_render::can_merge_scope(doc, &scope)
    }

    /// Whether [`merge_clipping_mask`] would apply to `path`, without mutating
    /// the document or recording history. The UI gates the menu item on it.
    ///
    /// [`merge_clipping_mask`]: qobject::PictureView::merge_clipping_mask
    pub fn can_merge_clipping_mask(&self, path: &QString) -> bool {
        let path = path.to_string();
        if path.is_empty() {
            return false;
        }
        let Some(doc) = self.rust().session.doc.as_ref() else {
            return false;
        };
        pictura_render::can_merge_scope(doc, &pictura_render::MergeScope::ClippingMask(&path))
    }

    /// Merge every eye-visible layer, anchored on `path`. Returns the merged
    /// node's path, empty on refusal (including a hidden active layer).
    pub fn merge_visible(mut self: Pin<&mut Self>, path: &QString) -> QString {
        self.as_mut()
            .merge_scope_changed(OwnedScope::Visible(path.to_string()), "Merge Visible")
            .map_or_else(QString::default, |outcome| {
                QString::from(outcome.path.as_str())
            })
    }

    /// Collapse the clipping group above `path` into its raster base. Returns
    /// the number of inputs replaced, 0 on refusal.
    pub fn merge_clipping_mask(mut self: Pin<&mut Self>, path: &QString) -> i32 {
        self.as_mut()
            .merge_scope_changed(
                OwnedScope::ClippingMask(path.to_string()),
                "Merge Clipping Mask",
            )
            .map_or(0, |outcome| outcome.count as i32)
    }

    /// Flatten the whole tree into one opaque Background layer. Returns the
    /// number of layers replaced, 0 on refusal.
    pub fn flatten_image(mut self: Pin<&mut Self>) -> i32 {
        let applied = self.as_mut().document_op(
            "Flatten Image",
            JobBar::Counted,
            |doc| {
                let outcome = pictura_render::flatten(doc).map_err(|_| {
                    pictura_error::Error::new(
                        pictura_error::ErrorCode::InvalidArg,
                        "the document selection cannot be merged",
                    )
                })?;
                Ok((outcome.replaced > 0).then_some(Outcome {
                    path: outcome.path,
                    count: outcome.replaced,
                    rect: None,
                }))
            },
            |rust, _| {
                rust.select_only_layer("0");
                Edit::Structural { damage: None }
            },
        );
        applied
            .then(|| self.rust().last_outcome().map(|o| o.count as i32))
            .flatten()
            .unwrap_or(0)
    }

    /// `Layer from Background…`: clear the flag and unlock the layer at `path`.
    /// Returns false (no history) when it is not the Background.
    pub fn layer_from_background(mut self: Pin<&mut Self>, path: &QString) -> bool {
        let path = path.to_string();
        let mut changed = false;
        self.as_mut().edit("Layer from Background", |rust| {
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            changed = pictura_render::layer_from_background(doc, &path);
            if !changed {
                return Edit::None;
            }
            rust.select_only_layer(&path);
            Edit::Structural { damage: None }
        });
        changed
    }

    /// `Layer from Background…` with the dialog's chosen name and color: clear
    /// the flag, unlock, rename to `name` (or inherit the engine's next free
    /// `Layer N` when `name` is empty), and set the color label. Records one
    /// "Layer from Background" state; false (no state) for a non-Background or a
    /// color outside `0..=7`.
    pub fn convert_background(
        mut self: Pin<&mut Self>,
        path: &QString,
        name: &QString,
        color: i32,
    ) -> bool {
        if !(0..=7).contains(&color) {
            return false;
        }
        let path = path.to_string();
        let name = name.to_string();
        let mut changed = false;
        self.as_mut().edit("Layer from Background", |rust| {
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            if !pictura_render::layer_from_background(doc, &path) {
                return Edit::None;
            }
            if let Some(layer) = pictura_render::resolve_path_mut(doc, &path) {
                if !name.is_empty() {
                    layer.name = name.clone();
                }
                layer.color = ColorLabel::from_byte(color as u8);
            }
            changed = true;
            rust.select_only_layer(&path);
            Edit::Structural { damage: None }
        });
        changed
    }

    /// `Background From Layer`: flag the layer at `path`, fill its transparent
    /// pixels with the background color, and move it to the bottom. Returns
    /// false (no history) for a group, an adjustment/fill-content layer, or an
    /// existing Background.
    pub fn background_from_layer(mut self: Pin<&mut Self>, path: &QString) -> bool {
        let path = path.to_string();
        let mut changed = false;
        self.as_mut().edit("Background From Layer", |rust| {
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            changed = pictura_render::background_from_layer(doc, &path);
            if !changed {
                return Edit::None;
            }
            rust.select_only_layer("0");
            Edit::Structural { damage: None }
        });
        changed
    }

    /// Run a merge scope as a document command; its outcome when it applied
    /// at once, `None` for a refusal or a started job.
    fn merge_scope_changed(
        mut self: Pin<&mut Self>,
        scope: OwnedScope,
        label: &str,
    ) -> Option<Outcome> {
        let before = self.rust().session.doc.as_ref().and_then(|doc| {
            let paths = merge_scope_paths(doc, &scope.scope())?;
            let refs: Vec<&str> = paths.iter().map(String::as_str).collect();
            pictura_render::damage::influence_paths(doc, &refs)
        });
        let applied = self.as_mut().document_op(
            label,
            JobBar::Counted,
            move |doc| {
                let outcome = pictura_render::merge_scope(doc, scope.scope()).map_err(|_| {
                    pictura_error::Error::new(
                        pictura_error::ErrorCode::InvalidArg,
                        "the document selection cannot be merged",
                    )
                })?;
                Ok((outcome.replaced > 0).then_some(Outcome {
                    path: outcome.path,
                    count: outcome.replaced,
                    rect: None,
                }))
            },
            move |rust, outcome| {
                let target = rust.merge_target(&outcome.path);
                rust.set_layer_target(target);
                structural_before(before)
            },
        );
        applied
            .then(|| self.rust().last_outcome().cloned())
            .flatten()
    }
}
