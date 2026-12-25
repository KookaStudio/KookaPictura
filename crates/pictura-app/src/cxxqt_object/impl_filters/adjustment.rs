use crate::cxxqt_object::edit::Edit;
use crate::cxxqt_object::image_view::default_layer_mask;
use crate::cxxqt_object::impl_layers_create::{decode_blend_key, decode_color};
use crate::cxxqt_object::layer_codec::adjustment_layer_in_mode;
use crate::cxxqt_object::qobject;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::{BlendMode, Layer};

/// The New Layer dialog's choices for an adjustment layer.
pub(in crate::cxxqt_object) struct NewLayerOptions {
    pub name: String,
    pub color: i32,
    pub blend_key: String,
    pub opacity: i32,
    pub clipping: bool,
}

/// An empty name keeps the catalogue title; an unknown blend key falls back to
/// Normal.
pub(in crate::cxxqt_object) fn apply_new_layer_options(
    layer: &mut Layer,
    options: &NewLayerOptions,
) {
    if !options.name.is_empty() {
        layer.name = options.name.clone();
    }
    layer.color = decode_color(options.color);
    layer.blend = decode_blend_key(&options.blend_key).unwrap_or(BlendMode::Normal);
    layer.opacity = options.opacity.clamp(0, 255) as u8;
    layer.clipping = options.clipping;
}

impl qobject::PictureView {
    pub fn add_adjustment(self: Pin<&mut Self>, kind: &QString) -> bool {
        self.add_adjustment_with(&kind.to_string(), None)
    }

    pub(in crate::cxxqt_object) fn add_adjustment_with(
        self: Pin<&mut Self>,
        kind: &str,
        options: Option<&NewLayerOptions>,
    ) -> bool {
        self.add_adjustment_with_data(kind, options, None)
    }

    pub(in crate::cxxqt_object) fn add_adjustment_with_data(
        mut self: Pin<&mut Self>,
        kind: &str,
        options: Option<&NewLayerOptions>,
        data: Option<pictura_core::AdjustmentData>,
    ) -> bool {
        if !crate::cxxqt_object::image_adjust::adjustment_permitted(self.rust(), kind, true) {
            return false;
        }
        if self.rust().modal_transform_blocks_edit() {
            return false;
        }
        let (anchor, use_mask, mask, cmyk) = {
            let rust = self.rust();
            let Some(doc) = rust.session.doc.as_ref() else {
                return false;
            };
            let mask = if rust.preferences.add_mask_by_default() {
                Some(default_layer_mask(
                    doc,
                    rust.session
                        .selection
                        .as_ref()
                        .map(|selection| selection.coverage()),
                ))
            } else {
                None
            };
            (
                rust.layer_target.anchor().unwrap_or("").to_string(),
                rust.preferences.add_mask_by_default(),
                mask,
                pictura_render::document_color_mode(doc) == pictura_core::ColorMode::Cmyk,
            )
        };
        let Some(mut layer) = adjustment_layer_in_mode(kind, mask, cmyk) else {
            return false;
        };
        if let Some(data) = data {
            pictura_codec::edit_layer(&mut layer, |parts| parts.adjustment = Some(data));
        }
        if let Some(options) = options {
            apply_new_layer_options(&mut layer, options);
        }
        let mut created = String::new();
        let pushed = match self.as_mut().rust_mut().session.doc.as_mut() {
            Some(doc) => {
                created = pictura_render::insert_layer(doc, &anchor, layer);
                !created.is_empty()
            }
            None => false,
        };
        if pushed {
            let region = self
                .rust()
                .session
                .doc
                .as_ref()
                .and_then(|doc| pictura_render::damage::influence(doc, &created));
            // A masked adjustment is confined to its mask; an unmasked one spans
            // the canvas and falls back to a full recomposite.
            let outcome = match region {
                // Creation adds a row, so the panel must refresh even when
                // the recomposite is limited to the new mask's region.
                Some(rect) => Edit::regions(vec![rect], true),
                None => Edit::Full,
            };
            self.as_mut().edit("Adjustment", |rust| {
                // Inserting below the top shifts every later path, so the
                // path-keyed link sets no longer name the same layers.
                rust.session.link_sets.clear();
                rust.session.link_remap = None;
                rust.select_only_layer(&created);
                if use_mask {
                    // The created mask becomes the edit target, as CS6 selects
                    // its thumbnail; mask solo stays off.
                    let has_mask = rust
                        .session
                        .doc
                        .as_ref()
                        .and_then(|doc| pictura_render::resolve_path(doc, &created))
                        .is_some_and(|layer| layer.mask.is_some());
                    if has_mask {
                        rust.layers.set_edit_target(Some(created.clone()));
                    }
                }
                // A recomposite is not a structural edit, so clear the solo
                // snapshot explicitly.
                rust.session.solo_snapshot = None;
                outcome
            });
        }
        pushed
    }
}
