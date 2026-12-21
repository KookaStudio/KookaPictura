//! The Layer Style dialog and the Layer > Layer Style commands. Free functions
//! over a [`PictureView`] (their own bridge, so the `PictureView` declaration
//! list does not grow).
//!
//! The dialog edits live: each control writes one `"<effect>.<field>"` value
//! and recomposites without a history state; OK records the visit as one state
//! and Cancel re-applies the current state, dropping every live edit. The
//! copied style is app-wide, as CS6's is, so it pastes across documents.
//!
//! [`PictureView`]: super::qobject::PictureView

mod imp;
mod presets;

use super::qobject::PictureView;
pub(super) use imp::*;
pub(crate) use presets::apply_style_preset_to_layer;
use presets::{
    style_builtin_count, style_builtin_name, style_builtin_preset, style_preset_apply,
    style_preset_can_apply, style_preset_thumbnail,
};

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;
        include!("cxx-qt-lib/qstringlist.h");
        type QStringList = cxx_qt_lib::QStringList;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// Whether the layer at `path` can carry a style (not a group or the Background).
        fn layer_style_can_edit(view: &PictureView, path: &QString) -> bool;

        /// Whether the layer at `path` carries any effect, on or off.
        fn layer_style_has(view: &PictureView, path: &QString) -> bool;

        /// Whether the layer at `path` has any Blending Options away from defaults.
        fn layer_style_has_blending(view: &PictureView, path: &QString) -> bool;

        /// The ten effect dialog keys, in CS6 list order.
        fn layer_style_effect_names() -> QStringList;

        /// The document's global-light angle in degrees; NaN without a document.
        fn layer_style_global_angle(view: &PictureView) -> f64;

        /// The document's global-light altitude in degrees; NaN without a document.
        fn layer_style_global_altitude(view: &PictureView) -> f64;

        /// Set the document's global light, recording one "Global Light" state
        /// when either value changes. False when refused or unchanged.
        fn layer_style_set_global_light(
            view: Pin<&mut PictureView>,
            angle: i32,
            altitude: i32,
        ) -> bool;

        /// Whether the layer at `path` has a style this command can bake.
        fn layer_style_can_rasterize(view: &PictureView, path: &QString) -> bool;

        /// Bake the layer's style into its pixels and remove the style block,
        /// recording one "Rasterize Layer Style" state. False when refused.
        fn rasterize_layer_style(view: Pin<&mut PictureView>, path: &QString) -> bool;

        /// Whether the layer at `path` can be exploded into style layers.
        fn layer_style_can_create_layers(view: &PictureView, path: &QString) -> bool;

        /// Explode the layer's style into pixel layers, recording one
        /// "Create Layers" state. Returns how many layers were created.
        fn layer_style_create_layers(view: Pin<&mut PictureView>, path: &QString) -> i32;

        /// The value of `key` (`"<effect>.<field>"`, `"<effect>.on"`, `"fx.visible"` or `"blending.<option>"`) on the layer at `path`; colours pack as 0xRRGGBB, blend modes and choices are indices. NaN for an unknown key or path.
        fn layer_style_value(view: &PictureView, path: &QString, key: &QString) -> f64;

        /// Set `key` on the layer at `path` and refresh its paint bounds, without a history state. False when refused or unchanged.
        fn layer_style_set(
            view: Pin<&mut PictureView>,
            path: &QString,
            key: &QString,
            value: f64,
        ) -> bool;

        /// The contour at `key` (`"bevel.glossContour"` / `"bevel.edgeContour"`) as `"x,y x,y …"`; empty for an unknown key.
        fn layer_style_contour(view: &PictureView, path: &QString, key: &QString) -> QString;

        /// Write `key`'s contour from `"x,y x,y …"`. False when refused or unchanged.
        fn layer_style_set_contour(
            view: Pin<&mut PictureView>,
            path: &QString,
            key: &QString,
            points: &QString,
        ) -> bool;

        /// The Gradient Overlay's colour stops as `"loc:rrggbb …"`; empty for an unknown key.
        fn layer_style_gradient(view: &PictureView, path: &QString, key: &QString) -> QString;

        /// Write the Gradient Overlay's colour stops from `"loc:rrggbb …"`. False when refused or unchanged.
        fn layer_style_set_gradient(
            view: Pin<&mut PictureView>,
            path: &QString,
            key: &QString,
            gradient: &QString,
        ) -> bool;

        /// Whether Copy Layer Style can capture the layer's effect blocks or channel restrictions.
        fn layer_style_can_copy(view: &PictureView, path: &QString) -> bool;

        /// The document's colour-channel names; empty unless the document is RGB.
        fn layer_style_channel_names(view: &PictureView, path: &QString) -> QStringList;

        /// Set the composite-source Blend If range on the layer at `path` and
        /// refresh its paint bounds, without a history state; `(0, 65535)` restores the
        /// default. False when refused or unchanged.
        fn layer_style_set_blend_if(
            view: Pin<&mut PictureView>,
            path: &QString,
            source_black: i32,
            source_white: i32,
        ) -> bool;

        fn layer_style_blend_if_status(view: &PictureView, path: &QString) -> i32;
        fn layer_style_blend_if_word(
            view: &PictureView,
            path: &QString,
            channel: i32,
            dest: bool,
            white: bool,
        ) -> i32;
        fn layer_style_blend_if_range(
            view: Pin<&mut PictureView>,
            path: &QString,
            channel: i32,
            dest: bool,
            black: i32,
            white: i32,
        ) -> bool;
        fn layer_style_replace_blend_if(view: Pin<&mut PictureView>, path: &QString) -> bool;

        /// The built-in patterns a Pattern Overlay offers, in `patternOverlay.pattern` order.
        fn layer_style_pattern_names() -> QStringList;

        fn layer_style_apply_preset(
            view: Pin<&mut PictureView>,
            path: &QString,
            data: &[u8],
        ) -> bool;

        fn layer_style_apply_pattern(
            view: Pin<&mut PictureView>,
            path: &QString,
            data: &[u8],
        ) -> bool;

        fn layer_style_instance_count(view: &PictureView, path: &QString, kind: &QString) -> i32;
        fn layer_style_edit_instances(
            view: Pin<&mut PictureView>,
            path: &QString,
            kind: &QString,
            index: i32,
            action: &QString,
        ) -> bool;

        /// Run the dialog fx menu's `showAll`, `deleteHidden` or `resetList`
        /// on the layer at `path`. False when nothing changed.
        fn layer_style_edit_list(
            view: Pin<&mut PictureView>,
            path: &QString,
            action: &QString,
        ) -> bool;

        /// The field names of the effect `kind`, as dialog keys after `"<effect>."`.
        fn layer_style_field_names(kind: &QString) -> QStringList;

        /// CS6's factory value of `kind`'s `field`; NaN when unknown.
        fn layer_style_field_default(kind: &QString, field: &QString) -> f64;

        fn layer_style_begin_preview(view: Pin<&mut PictureView>) -> bool;
        fn layer_style_show_preview(view: Pin<&mut PictureView>, show: bool);
        fn layer_style_end_preview(
            view: Pin<&mut PictureView>,
            commit: bool,
            dirty: bool,
            label: &QString,
        );
        fn layer_style_make_preset(
            view: &PictureView,
            path: &QString,
            name: &QString,
            include_effects: bool,
            include_blend: bool,
        ) -> Vec<u8>;

        /// Record the live edits as one state named `label`.
        fn layer_style_commit(view: Pin<&mut PictureView>, label: &QString);

        /// Drop every live edit by re-applying the current history state.
        fn layer_style_cancel(view: Pin<&mut PictureView>);

        /// Copy the style of the layer at `path` to the app-wide style clipboard. False when it cannot carry one.
        fn layer_style_copy(view: &PictureView, path: &QString) -> bool;

        /// Whether a copied style is waiting to be pasted.
        fn layer_style_can_paste() -> bool;

        /// Replace the style of every layer in `paths` with the copied one. Returns how many changed.
        fn layer_style_paste(view: Pin<&mut PictureView>, paths: &QStringList) -> i32;

        /// Remove every effect from `paths`. Returns how many changed.
        fn layer_style_clear(view: Pin<&mut PictureView>, paths: &QStringList) -> i32;

        /// Whether [`layer_effects_drop`] would apply, without changing anything.
        fn layer_effects_can_drop(
            view: &PictureView,
            source: &QString,
            effect: &QString,
            target: &QString,
            copy: bool,
        ) -> bool;

        /// Move (or, with `copy`, copy) the effect `effect` (a panel key such as
        /// `dropShadow#1`, or empty for the whole Effects bar) from the layer at
        /// `source` to the one at `target`, as one history state. False, with
        /// nothing recorded, when the drop does not apply.
        fn layer_effects_drop(
            view: Pin<&mut PictureView>,
            source: &QString,
            effect: &QString,
            target: &QString,
            copy: bool,
        ) -> bool;

        /// Scale the pixel-sized effect parameters on `paths` by `percent`. Returns how many changed.
        fn layer_style_scale(view: Pin<&mut PictureView>, paths: &QStringList, percent: f64)
            -> i32;

        /// Whether any layer's effects are currently shown (`visible`) or hidden by the master switch.
        fn layer_style_any_visible(view: &PictureView, visible: bool) -> bool;

        /// Show or hide every layer's effects. Returns how many layers changed.
        fn layer_style_set_all_visible(view: Pin<&mut PictureView>, visible: bool) -> i32;

        /// Apply the native style preset `data` to every layer in `paths` that can
        /// carry a style, as one "Apply Style" history state; `append` adds its
        /// effects to each layer's style. Returns how many changed.
        fn style_preset_apply(
            view: Pin<&mut PictureView>,
            paths: &QStringList,
            data: &[u8],
            append: bool,
        ) -> i32;

        /// Whether the layer at `path` can take a style preset.
        fn style_preset_can_apply(view: &PictureView, path: &QString) -> bool;

        /// A `size`-square RGBA8 thumbnail of the style preset `data`, or empty.
        fn style_preset_thumbnail(data: &[u8], size: i32) -> Vec<u8>;

        /// The number of default styles.
        fn style_builtin_count() -> i32;

        /// Default style `index`'s name, or empty.
        fn style_builtin_name(index: i32) -> QString;

        /// Default style `index` as a native preset, or empty.
        fn style_builtin_preset(index: i32) -> Vec<u8>;
    }
}
