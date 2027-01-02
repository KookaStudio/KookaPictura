//! The paint tool bridges beyond the Brush: Color Replacement, Mixer Brush,
//! the stamps (Clone Stamp, Pattern Stamp, History Brush), the Art History
//! Brush, the erasers, and the retouch tools (Blur, Sharpen, Smudge) and
//! toning tools (Dodge, Burn, Sponge). Free functions over a [`PictureView`] (their own
//! bridge, so the `PictureView` declaration list does not grow). Each only *begins* a stroke — of its [`StrokeKind`], or
//! one whose colour comes from a [`StampSource`]; the live stroke then runs
//! through the Brush's `paint_dab` / `end_paint` / `cancel_paint`, so the
//! preview and the one history state per stroke (`"Color Replacement Tool"`,
//! `"Mixer Brush Tool"`, `"Clone Stamp"`, `"Pattern Stamp"`, `"History
//! Brush"`, `"Art History Brush"`, `"Eraser"`, `"Background Eraser"`,
//! `"Blur"`, `"Sharpen"`, `"Smudge"`, `"Dodge"`, `"Burn"`, `"Sponge"`) are shared. The Magic Eraser is one click and records `"Magic Eraser"` itself,
//! as do the fill tools in [`fills`].
//!
//! [`PictureView`]: super::qobject::PictureView

mod brush_tip;
pub(super) mod clone_overlay;
pub(super) mod fills;
mod imp;
mod mixer;
mod native;
mod patterns;
mod replay;

use super::eyedropper_sample::{sample_argb_scoped, sample_argb_shown};
use super::qobject::PictureView;
use brush_tip::{bristle_preview, brush_erodible_wear, brush_preset_from_tip, intern_brush_tip};
use clone_overlay::*;
use imp::*;
use mixer::*;
use native::*;
use patterns::*;
use replay::*;

#[cxx_qt::bridge]
pub mod ffi {
    /// The Brush panel's dynamics: one block per option set. Controls are the
    /// index `Control::to_index` uses (0 Off, 1 Fade, 2 Pen Pressure, 3 Pen
    /// Tilt, 4 Stylus Wheel, 5 Rotation, 6 Initial Direction, 7 Direction),
    /// and each `*_fade` is the Fade step count beside it.
    #[namespace = "pictura"]
    struct PaintDynamics {
        shape_enabled: bool,
        size_control: i32,
        size_fade: i32,
        min_diameter: i32,
        angle_control: i32,
        angle_fade: i32,
        roundness_control: i32,
        roundness_fade: i32,
        min_roundness: i32,
        tilt_scale: i32,
        brush_projection: bool,
        scatter_enabled: bool,
        scatter_control: i32,
        scatter_fade: i32,
        both_axes: bool,
        count_control: i32,
        count_fade: i32,
        count_jitter: i32,
        color_enabled: bool,
        apply_per_tip: bool,
        fg_bg_jitter: i32,
        fg_bg_control: i32,
        fg_bg_fade: i32,
        hue_jitter: i32,
        saturation_jitter: i32,
        brightness_jitter: i32,
        purity: i32,
        transfer_enabled: bool,
        opacity_jitter: i32,
        opacity_control: i32,
        opacity_fade: i32,
        flow_jitter: i32,
        flow_control: i32,
        flow_fade: i32,
        pose_enabled: bool,
        pose_tilt_x: i32,
        pose_tilt_y: i32,
        pose_rotation: i32,
        pose_pressure: i32,
        override_tilt_x: bool,
        override_tilt_y: bool,
        override_rotation: bool,
        override_pressure: bool,
        lock_shape: bool,
        lock_scatter: bool,
        lock_color: bool,
        lock_transfer: bool,
        lock_pose: bool,
        lock_texture: bool,
        lock_dual: bool,
        /// Texture: `texture_pattern` indexes the generated patterns, `texture_mode` the
        /// CS6 Texture mode menu, `texture_scale` 1–1000 %, depths 0–100 %,
        /// brightness and contrast −150…150.
        texture_enabled: bool,
        texture_pattern: i32,
        texture_invert: bool,
        texture_scale: i32,
        texture_each_tip: bool,
        texture_mode: i32,
        texture_depth: i32,
        texture_min_depth: i32,
        texture_depth_jitter: i32,
        texture_depth_control: i32,
        texture_depth_fade: i32,
        texture_brightness: i32,
        texture_contrast: i32,
        /// Dual Brush: `dual_mode` indexes the CS6 Dual Brush mode menu; the
        /// secondary tip is round, or the sampled tip `intern_brush_tip`
        /// returned `dual_tip` for (0 is round). `dual_flip` mirrors it.
        dual_enabled: bool,
        dual_mode: i32,
        dual_diameter: i32,
        dual_hardness: i32,
        dual_spacing: i32,
        dual_scatter: i32,
        dual_both_axes: bool,
        dual_count: i32,
        dual_flip: bool,
        dual_tip: u64,
    }

    #[namespace = "pictura"]
    struct PaintMediaTip {
        kind: i32,
        shape: i32,
        softness: i32,
        wear: f64,
        distortion: i32,
        granularity: i32,
        spatter_size: i32,
        spatter_amount: i32,
    }

    /// The brush tip every paint tool here shares: the Brush panel's Brush Tip
    /// Shape. `diameter` 1–5000 px, `hardness` and `roundness` 0–100 %,
    /// `angle` −180–180°, `spacing` a percentage of the diameter. The
    /// dynamics: `count` dabs per step (1–16), `scatter` % of the diameter,
    /// `size_jitter` / `roundness_jitter` %, `angle_jitter` degrees, and
    /// `grain` % (the pencil's paper texture), `wet_edges` (Wet Edges), and
    /// the Noise and Smoothing toggles.
    #[namespace = "pictura"]
    struct PaintTip {
        diameter: i32,
        hardness: i32,
        roundness: i32,
        angle: i32,
        spacing: i32,
        scatter: i32,
        count: i32,
        size_jitter: i32,
        angle_jitter: i32,
        roundness_jitter: i32,
        grain: i32,
        wet_edges: bool,
        dynamics: PaintDynamics,
        bristle_enabled: bool,
        bristle_shape: i32,
        bristle_density: i32,
        bristle_length: i32,
        bristle_thickness: i32,
        bristle_stiffness: i32,
        noise: bool,
        smoothing: bool,
        media: PaintMediaTip,
    }

    #[namespace = "pictura"]
    struct BrushPresetOptions {
        capture_size: bool,
        include_tool_settings: bool,
        opacity: i32,
        flow: i32,
        mode: QString,
        color: QString,
        dynamics: QString,
        flip_x: bool,
        flip_y: bool,
        airbrush: bool,
    }

    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;
        include!("cxx-qt-lib/qimage.h");
        type QImage = cxx_qt_lib::QImage;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        #[allow(clippy::too_many_arguments)]
        fn clone_overlay_source(
            view: Pin<&mut PictureView>,
            left: i32,
            top: i32,
            width: i32,
            height: i32,
            scope: i32,
            ignore_adjustments: bool,
            snapshot: bool,
            actual_left: &mut i32,
            actual_top: &mut i32,
            actual_step: &mut i32,
            image_id: &mut u64,
            busy: &mut bool,
        ) -> QImage;
        fn clone_overlay_cancel(view: Pin<&mut PictureView>);
        fn clone_overlay_test_delay(view: Pin<&mut PictureView>, milliseconds: u64);

        /// Begin a Color Replacement stroke on the active pixel layer, painting
        /// `foreground` (`0xAARRGGBB`); `background` is the Background Swatch
        /// reference. `mode` 0 Normal … 24 Luminosity (23 Color), `sampling`
        /// 0 Continuous / 1 Once / 2 Background Swatch, `limits` 0
        /// Discontiguous / 1 Contiguous / 2 Find Edges, `tolerance` 0–100 %.
        /// False without a visible lone pixel layer, when its pixels are
        /// locked, mid-stroke, or on a Bitmap, Indexed, or Multichannel
        /// document.
        fn begin_color_replacement(
            view: Pin<&mut PictureView>,
            foreground: u32,
            background: u32,
            tip: &PaintTip,
            mode: i32,
            sampling: i32,
            limits: i32,
            tolerance: i32,
            antialias: bool,
        ) -> bool;

        /// The number of Color Replacement modes (25).
        fn color_replacement_mode_count() -> i32;

        /// Color Replacement mode `index`'s CS6 menu label, or empty out of
        /// range.
        fn color_replacement_mode_name(index: i32) -> QString;

        /// Whether a document of `depth_bits` offers Color Replacement mode
        /// `index`; false out of range.
        fn color_replacement_mode_allowed(index: i32, depth_bits: i32) -> bool;

        /// Whether the Color Replacement tool is available in `mode` (an
        /// `image_mode` name): false for `bitmap`, `indexed`, and
        /// `multichannel`.
        fn color_replacement_available(mode: &QString) -> bool;

        /// Begin a Mixer Brush stroke with `reservoir` (`0xAARRGGBB`; alpha 0
        /// is a clean brush) on the brush. `wet`, `load`, `mix`, and `flow` are
        /// 0–100 %. With `sample_all` the pickup reads the composite. `opacity`
        /// caps the deposit and `mode` is a Brush mode (`"normal"`, …). False
        /// as for `begin_color_replacement`.
        fn begin_mixer_brush(
            view: Pin<&mut PictureView>,
            reservoir: u32,
            sampled_load: &QImage,
            tip: &PaintTip,
            wet: i32,
            load: i32,
            mix: i32,
            flow: i32,
            sample_all: bool,
            opacity: i32,
            mode: &QString,
        ) -> bool;

        /// The paint on the brush of the active Mixer Brush stroke
        /// (`0xAARRGGBB`), or 0 without one. Read before `end_paint` to carry
        /// the brush into the next stroke.
        fn mixer_reservoir(view: &PictureView) -> u32;
        fn mixer_sampled_load(view: &PictureView) -> QImage;
        /// Return the varying load, or a null image in solid mode. Write the
        /// representative color only when the tip covers visible paint.
        fn sample_mixer_load(
            view: Pin<&mut PictureView>,
            x: i32,
            y: i32,
            tip: &PaintTip,
            solid: bool,
            reservoir: &mut u32,
        ) -> QImage;

        /// Begin a Clone Stamp stroke painting what lies at `(offset_x,
        /// offset_y)` from each pixel, snapshotted now, through the Clone
        /// Source transform about document point `(anchor_x, anchor_y)`: W / H
        /// as `scale_x` / `scale_y` (negative flips) and `angle` degrees
        /// counter-clockwise. `sampling` 0 Current Layer / 1 Current And Below /
        /// 2 All Layers; `ignore_adjustments` applies to All Layers. `mode` is a
        /// Brush mode (`"normal"`, …). False without a visible lone pixel layer,
        /// when its pixels are locked, for an untransformed zero offset or a
        /// zero scale, or mid-stroke.
        fn begin_clone_stamp(
            view: Pin<&mut PictureView>,
            tip: &PaintTip,
            opacity: i32,
            flow: i32,
            mode: &QString,
            offset_x: i32,
            offset_y: i32,
            anchor_x: f64,
            anchor_y: f64,
            scale_x: f64,
            scale_y: f64,
            angle: f64,
            sampling: i32,
            ignore_adjustments: bool,
        ) -> bool;

        /// Begin a Pattern Stamp stroke painting built-in pattern `pattern`
        /// tiled from document point `(origin_x, origin_y)`. False as for
        /// `begin_clone_stamp`, or for an unknown pattern.
        fn begin_pattern_stamp(
            view: Pin<&mut PictureView>,
            tip: &PaintTip,
            opacity: i32,
            flow: i32,
            mode: &QString,
            pattern: i32,
            origin_x: i32,
            origin_y: i32,
        ) -> bool;

        fn begin_pattern_preset(
            view: Pin<&mut PictureView>,
            tip: &PaintTip,
            opacity: i32,
            flow: i32,
            mode: &QString,
            file: &[u8],
            origin_x: i32,
            origin_y: i32,
        ) -> bool;

        /// Begin a History Brush stroke painting the active layer as it was in
        /// the brush source state. False as for `begin_clone_stamp`, or when
        /// the source state has no pixel layer at the active path.
        fn begin_history_brush(
            view: Pin<&mut PictureView>,
            tip: &PaintTip,
            opacity: i32,
            flow: i32,
            mode: &QString,
        ) -> bool;

        /// Add a pointer sample to the active stroke with tablet tilt
        /// (degrees), rotation (degrees), and stylus wheel (0–1). `paint_dab`
        /// is this with zero pose.
        fn paint_dab_pose(
            view: Pin<&mut PictureView>,
            x: f64,
            y: f64,
            pressure: f64,
            tilt_x: f64,
            tilt_y: f64,
            rotation: f64,
            wheel: f64,
        ) -> bool;

        /// Dab again at the active stroke's last sample, for a button held
        /// still. False when no CPU stroke is open or no pixel changed.
        fn paint_hold(view: Pin<&mut PictureView>) -> bool;

        /// Begin an Art History Brush stroke: stylized strokes coloured from
        /// the active layer as it was in the brush source state. `style` 0
        /// Tight Short … 9 Loose Curl Long, `area` in pixels, `tolerance`
        /// 0–100 %. False as for `begin_history_brush`, or on a 16/32-bit
        /// document.
        fn begin_art_history_brush(
            view: Pin<&mut PictureView>,
            tip: &PaintTip,
            opacity: i32,
            style: i32,
            area: i32,
            tolerance: i32,
        ) -> bool;

        /// The number of Art History Brush styles.
        fn art_history_style_count() -> i32;

        /// Art History Brush style `index`'s name, or empty out of range.
        fn art_history_style_name(index: i32) -> QString;

        /// Begin an Eraser stroke. `mode` 0 Brush / 1 Pencil / 2 Block;
        /// `background` (`0xAARRGGBB`) is what the Background or a
        /// transparency-locked layer is erased to. `zoom` is the canvas zoom
        /// (screen pixels per document pixel): the Block mode's side is a
        /// screen-space size, so it needs it. With `to_history` it paints
        /// the brush source state back (Erase To History). False as for
        /// `begin_clone_stamp`, or with `to_history` when the source state has
        /// no pixel layer at the active path.
        fn begin_eraser(
            view: Pin<&mut PictureView>,
            background: u32,
            tip: &PaintTip,
            mode: i32,
            opacity: i32,
            flow: i32,
            to_history: bool,
            zoom: f64,
        ) -> bool;

        /// The Block eraser's side in document pixels at `zoom`, so the
        /// canvas draws the cursor at the size the block erases.
        fn eraser_block_side_doc_px(zoom: f64) -> u32;

        /// Begin a Brush (or, `aliased`, Pencil) stroke painting `foreground`
        /// (`0xAARRGGBB`) with `tip` and its dynamics. `mode` is a Brush mode
        /// (`"normal"`, …); `auto_erase` paints `background` over the
        /// foreground (Pencil); `pressure_size` / `pressure_opacity` scale each
        /// dab by the sample pressure. False as for `begin_clone_stamp`.
        fn begin_brush(
            view: Pin<&mut PictureView>,
            foreground: u32,
            background: u32,
            tip: &PaintTip,
            opacity: i32,
            flow: i32,
            mode: &QString,
            aliased: bool,
            auto_erase: bool,
            pressure_size: bool,
            pressure_opacity: bool,
        ) -> bool;

        fn begin_sampled_brush(
            view: Pin<&mut PictureView>,
            foreground: u32,
            background: u32,
            tip: &PaintTip,
            opacity: i32,
            flow: i32,
            mode: &QString,
            aliased: bool,
            auto_erase: bool,
            pressure_size: bool,
            pressure_opacity: bool,
            preset: &[u8],
        ) -> bool;

        /// Begin a Background Eraser stroke. `sampling` 0 Continuous / 1 Once
        /// / 2 Background Swatch (`background`, `0xAARRGGBB`), `limits` 0
        /// Discontiguous / 1 Contiguous / 2 Find Edges, `tolerance` 0–100 %;
        /// with `protect_foreground` pixels matching `foreground` are kept. The
        /// Background is turned into a layer by the stroke; Lock Transparency is
        /// overridden. False as for `begin_clone_stamp`.
        fn begin_background_eraser(
            view: Pin<&mut PictureView>,
            foreground: u32,
            background: u32,
            tip: &PaintTip,
            sampling: i32,
            limits: i32,
            tolerance: i32,
            protect_foreground: bool,
            size_control: i32,
            tolerance_control: i32,
        ) -> bool;

        /// Magic Eraser: erase the region the Magic Wand floods from document
        /// point `(x, y)` — `tolerance` 0–255 per channel, `contiguous`, the
        /// active layer or with `sample_all` the composite — at `opacity`
        /// 0–100 %, with a softened edge when `antialias`. A Background is
        /// turned into a layer first; a transparency-locked layer is filled
        /// with `background` instead. One "Magic Eraser" state; false when
        /// nothing changed or the active layer cannot be edited.
        fn magic_erase_at(
            view: Pin<&mut PictureView>,
            x: i32,
            y: i32,
            tolerance: i32,
            antialias: bool,
            contiguous: bool,
            sample_all: bool,
            opacity: i32,
            background: u32,
        ) -> bool;

        /// Begin a Blur (or, `sharpen`, Sharpen) stroke working the active
        /// pixel layer by `strength` 0–100 % per dab. `mode` 0 Normal /
        /// 1 Darken / 2 Lighten / 3 Hue / 4 Saturation / 5 Color /
        /// 6 Luminosity; with `sample_all` the neighbourhood is read from the
        /// composite; `protect_detail` holds a sharpened pixel inside its
        /// neighbourhood's range. False as for `begin_clone_stamp`, or on a
        /// 16/32-bit document.
        fn begin_focus(
            view: Pin<&mut PictureView>,
            tip: &PaintTip,
            sharpen: bool,
            strength: i32,
            mode: i32,
            sample_all: bool,
            protect_detail: bool,
        ) -> bool;

        /// Begin a Smudge stroke laying down `strength` 0–100 % of the patch
        /// it carries per dab, in `mode` as for `begin_focus`; with
        /// `sample_all` it picks up from the composite, and with
        /// `finger_painting` it starts loaded with `foreground`
        /// (`0xAARRGGBB`). False as for `begin_focus`.
        fn begin_smudge(
            view: Pin<&mut PictureView>,
            foreground: u32,
            tip: &PaintTip,
            strength: i32,
            mode: i32,
            sample_all: bool,
            finger_painting: bool,
        ) -> bool;

        /// Begin a toning stroke: `tool` 0 Dodge / 1 Burn / 2 Sponge.
        /// `amount` 0–100 % is Dodge and Burn's Exposure and the Sponge's
        /// Flow. Dodge and Burn: `range` 0 Shadows / 1 Midtones /
        /// 2 Highlights, `protect_tones` keeps each pixel's colour, and
        /// `airbrush` keeps the effect building while the button is held.
        /// Sponge: `sponge` 0 Desaturate / 1 Saturate, `vibrance` eases off
        /// where there is little to do. False as for `begin_focus`.
        fn begin_tone(
            view: Pin<&mut PictureView>,
            tip: &PaintTip,
            tool: i32,
            amount: i32,
            range: i32,
            protect_tones: bool,
            sponge: i32,
            vibrance: bool,
            airbrush: bool,
        ) -> bool;

        /// A white stroke with `tip` along an S-curve on transparency, packed
        /// RGBA8888 `width` × `height`: the Brush panel's stroke preview.
        fn brush_erodible_wear(view: &PictureView) -> f64;

        fn brush_tip_preview(tip: &PaintTip, width: i32, height: i32) -> Vec<u8>;

        /// The Brush panel's rotatable bristle head for `tip`, turned by `yaw`
        /// and `pitch` degrees: back to front, eight floats per strand (root
        /// x, y, control x, y, tip x, y, half width, nearness 0-1) in a
        /// -1..1 square. Brush Pose overrides and Brush Projection apply.
        /// Empty when `tip` is not a bristle tip.
        fn bristle_preview(tip: &PaintTip, yaw: f64, pitch: f64) -> Vec<f32>;

        /// The Dual Brush key of native Brushes library row `preset`'s
        /// sampled tip, decoded once per distinct row, with the sample's longer
        /// side in `sample_size`; 0 and size 0 when the row is not a sampled
        /// brush.
        fn intern_brush_tip(preset: &[u8], sample_size: &mut i32) -> u64;

        /// One white step of `tip` (its dynamics included) centred on an
        /// `edge`² transparent square, scaled down to fit, packed RGBA8888:
        /// the brush preset picker's thumbnails.
        fn brush_dab_preview(tip: &PaintTip, edge: i32) -> Vec<u8>;

        /// Native Brushes library bytes for a new brush preset from `tip`, or
        /// empty on refusal. Reuses `sampled` native bytes' coverage when set.
        fn brush_preset_from_tip(
            name: &QString,
            tip: &PaintTip,
            options: &BrushPresetOptions,
            sampled: &[u8],
        ) -> Vec<u8>;

        /// The number of built-in patterns.
        fn stamp_pattern_count() -> i32;
        fn managed_pattern_count() -> i32;

        /// Built-in pattern `index`'s name, or empty out of range.
        fn stamp_pattern_name(index: i32) -> QString;
        fn stamp_pattern_id(index: i32) -> QString;

        /// Built-in pattern `index` as packed RGBA8888, `stamp_pattern_side()`
        /// square; empty out of range.
        fn stamp_pattern_tile(index: i32) -> Vec<u8>;

        /// The side of every built-in pattern tile, in pixels.
        fn stamp_pattern_side() -> i32;

        /// The History panel row of the brush source: the state index (the
        /// oldest state by default), or -1 when the source is a snapshot or a
        /// state the stack has dropped.
        fn history_brush_source_state(view: &PictureView) -> i32;

        /// The snapshot index of the brush source, or -1.
        fn history_brush_source_snapshot(view: &PictureView) -> i32;

        /// Point the History Brush at state (or, with `snapshot`, named
        /// snapshot) `index`. False when it does not exist.
        fn set_history_brush_source(
            view: Pin<&mut PictureView>,
            snapshot: bool,
            index: i32,
        ) -> bool;

        /// Replay a serialized Actions tool stroke (`ToolStroke` JSON) on the
        /// active layer. False, with a named diagnostic on the recorder hook,
        /// for a bad version/payload or an unplayable tool.
        // ponytail: cxx-qt 0.10 has no free qinvokable; the C++ Actions player
        // calls this bridge function directly, as it does the other tool begins.
        fn replay_tool_stroke(view: Pin<&mut PictureView>, payload: &QString) -> bool;

        /// The average `0xAARRGGBB` of a `size`×`size` box centred on `(x, y)`
        /// read from `scope` (0 Current Layer, 1 Current & Below, 2 All Layers,
        /// 3 All Layers No Adjustments, 4 Current & Below No Adjustments); 0
        /// without a document or when nothing is sampled.
        fn sample_argb_scoped(view: &PictureView, x: i32, y: i32, size: i32, scope: i32) -> u32;

        /// As `sample_argb_scoped`, read from the picture as shown, live
        /// previews included.
        fn sample_argb_shown(view: &PictureView, x: i32, y: i32, size: i32) -> u32;
    }
}
