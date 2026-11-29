use super::impl_core::{DeferredComposite, DeferredTransform};
use super::pdf_export::import::ffi::VectorPlaceResult;
use crate::layer_target::LayerTarget;
use cxx_qt_lib::QImage;
use pictura_core::PsdRect;
use pictura_render::CanvasDamage;
use std::cell::{Cell, OnceCell, RefCell};

/// A selection mask's `(Plane::ident, width)`: equal keys hold equal masks.
pub(super) type MaskKey = (u64, u32);

/// A filter dialog's reduced canvas copy and what it was built from.
pub(super) struct CanvasProxy {
    /// The document region, the scale's bits and the `content_revision`.
    pub(super) key: (PsdRect, u64, u64, u64),
    pub(super) proxy: pictura_render::FilterProxy,
}

/// The cached proof transform keyed by the setup fields it was built for.
pub(super) type ProofCache =
    RefCell<Option<((i32, i32, bool, bool, bool), pictura_color::ProofPreview)>>;

pub(super) struct TypeOutlineCache {
    pub(super) path: String,
    pub(super) revision: u64,
    pub(super) fonts: (u64, bool),
    pub(super) available: bool,
}

pub(super) struct PendingVectorPlace {
    pub doc: pictura_core::Document,
    pub target: LayerTarget,
    pub generation: u64,
    pub history_id: Option<u64>,
}

/// Backing Rust state for [`super::qobject::PictureView`].
pub struct PictureViewRust {
    /// The document, the selection, and the history: the state the document
    /// session owns.
    pub(super) session: crate::cxxqt_object::document_session::DocumentSession,
    /// History Options that affect capture: non-linear append, visibility
    /// states, and the automatic save snapshot.
    pub(super) history_allow_non_linear: bool,
    pub(super) history_visibility_undoable: bool,
    pub(super) history_auto_snapshot_on_save: bool,
    pub(super) pending_vector_place: Option<PendingVectorPlace>,
    /// A decoded camera raw file waiting for the Pictura Raw dialog (#400).
    pub(super) pending_raw: Option<Box<super::open_jobs::PendingRaw>>,
    pub(super) vector_place_result: VectorPlaceResult,
    pub(super) variables_dialog: Option<Box<super::variables::VariableSession>>,
    pub(super) variable_export: Option<Box<super::variables::ExportSession>>,
    /// View > Proof Setup / Proof Colors: application view state, never document
    /// or history state.
    pub(super) proof: super::proofing::ProofState,
    /// The cached proofing transform for `proof`, rebuilt when the setup changes.
    pub(super) proof_preview: ProofCache,
    pub(super) gamut_warning: super::proofing::GamutWarning,
    pub(super) gamut_check: OnceCell<Option<pictura_color::GamutCheck>>,
    /// The encoded committed selection outline and the selection revision it
    /// was built for. `None` until the outline is first requested.
    pub(super) selection_contour_cache: RefCell<Option<(u64, Vec<i32>)>>,
    /// How many times the committed outline has been traced, for the cache test.
    pub(super) selection_contour_computes: Cell<u64>,
    /// The selection mask's own bounds by [`MaskKey`]: every write to the mask
    /// drops its ident.
    pub(super) selection_bounds_cache: Cell<Option<(MaskKey, Option<PsdRect>)>>,
    /// How many times the bounds were scanned, for the cache test.
    pub(super) selection_bounds_computes: Cell<u64>,
    /// The selected-pixel count, keyed by the mask's `Plane::ident`.
    pub(super) selection_count_cache: Cell<Option<(u64, i32)>>,
    pub(super) path: Option<String>,
    /// The selected layer paths and the active path. The shared resolver turns
    /// this into the single tool-edit target.
    pub(super) layer_target: LayerTarget,
    /// The path calls edit the active shape layer's outline, not the Work
    /// Path (`paths.rs`).
    pub(super) path_on_layer: bool,
    pub(super) path_selection_focus: bool,
    /// The composite a live path drag on a shape layer has put off until its
    /// release: `Some(Some(rect))` to refresh, `Some(None)` to recomposite.
    pub(super) path_drag_damage: Option<Option<PsdRect>>,
    /// The Paths panel row the path calls edit when not on a shape layer.
    pub(super) active_path: super::paths::ActivePath,
    /// The Pen's open subpath on a layer outline, `(layer path, subpath)`:
    /// the outline is rebuilt from the mask bytes, which keep no session.
    pub(super) layer_path_editing: Option<(String, usize)>,
    /// The Pen's live mirror (#691): the axis and the join tolerance in
    /// document pixels, as `path_set_mirror` last set them.
    pub(super) path_mirror: Option<(pictura_core::path::MirrorAxis, f64)>,
    /// The subpath begun while the mirror was on; it is mirrored when it ends.
    pub(super) mirrored_subpath: Option<usize>,
    /// Output format remembered from the import source, used to preselect the
    /// Save As filter: a lowercased extension (`"png"`) or `"psd"` when native.
    pub(super) source_format: String,
    pub(super) interop: Option<crate::gpu::InteropState>,
    /// The layer whose raster mask is the edit target, so the brush, fill, and
    /// filters write its coverage; `None` edits the layer's pixels.
    pub(super) mask_edit_target: Option<String>,
    /// The document extra channel an action is currently editing; `None` means
    /// the RGB composite/layer target.
    pub(super) active_channel: Option<usize>,
    /// The layer whose raster mask is shown alone on the canvas (view-only, no
    /// history); `None` shows the composite. See `impl_core/display.rs`.
    pub(super) mask_solo: Option<String>,
    /// The layer whose mask is shown as the rubylith overlay, if any. View
    /// state: it never reaches the composite.
    pub(super) mask_overlay: Option<String>,
    /// Layer Mask Display Options: the rubylith colour (ARGB) and opacity (%).
    pub(super) mask_display: (u32, u8),
    /// Bumped whenever the overlay or its options change, so the shell knows
    /// to re-render it.
    pub(super) mask_overlay_revision: u64,
    /// The isolated set while the Layers panel's Selected filter is on: the
    /// panel paths Auto-Select may pick. `None` leaves Auto-Select unscoped.
    pub(super) isolation: Option<Vec<String>>,
    /// The expanded group paths, per document.
    pub(super) expanded_groups: Vec<String>,
    pub(super) move_base: Option<QImage>,
    /// Where a preview's backdrop patch sits; `None` for a whole-document base.
    pub(super) move_base_origin: Option<(i32, i32)>,
    /// The Color Range dialog's display-only image-window preview, if any.
    pub(super) color_range_preview: Option<super::color_range::ColorRangePreviewState>,
    /// The view a Move preview was built from; `None` for a full-resolution
    /// preview. Its images are then at the view's level, not 1:1.
    pub(super) move_view: Option<super::impl_transform::MoveView>,
    /// A non-Normal layer's blend preview inputs (#832); `None` for a Normal
    /// or view preview.
    pub(super) move_blend: Option<super::impl_transform::BlendPreview>,
    /// The view preview's images as pixels, for a lazy commit's stand-in tiles.
    pub(super) move_view_pixels: super::impl_transform::MoveViewPixels,
    pub(super) move_layer: Option<QImage>,
    /// The level a transform session's preview images were built at:
    /// `2^level` document pixels a preview pixel (#1297).
    pub(super) transform_preview_level: u32,
    pub(super) move_x: i32,
    pub(super) move_y: i32,
    /// The layers above a moving group over transparency, drawn back over the
    /// moving image so a Move preview keeps the document's stacking order
    /// (#1250); `None` when the moving group is topmost. `move_above_scale` is
    /// document pixels per image pixel.
    pub(super) move_above: Option<QImage>,
    pub(super) move_above_origin: Option<(i32, i32)>,
    pub(super) move_above_scale: i32,
    /// The presented level and rect `move_above` was built for; a pan or zoom
    /// makes its coverage stale.
    pub(super) move_above_presented: Option<(i32, PsdRect)>,
    /// Where a single pixel layer's moving image sits inside the layer's rect:
    /// the image covers only the layer's content (#1207), so a cached preview
    /// is placed at the moved rect plus this offset.
    pub(super) move_layer_offset: (i32, i32),
    pub(super) move_opacity: i32,
    pub(super) move_prepared_revision: u64,
    /// The move-group key (its paths joined by `\n`) the move-preview base was
    /// built from; empty when no whole-layer preview is prepared.
    pub(super) move_prepared_layer: String,
    /// The move group's union rect when the moving image is a rendered group.
    /// A rendered group is composited at the layers' positions and clipped to
    /// the canvas, so a move makes the cached image stale; the cache is reused
    /// only while this rect is unchanged.
    pub(super) move_prepared_union: Option<(i32, i32, i32, i32)>,
    pub(super) move_preview_cache_hit: bool,
    /// A Move drag is down. A landing composite must not clear its preview.
    pub(super) move_drag_active: bool,
    /// A layered RGB Move left its display tiles stale: the drag preview stays
    /// until the presented tiles rebuild from the moved layers.
    pub(super) lazy_move_pending: bool,
    pub(super) mask_move_baseline: Option<(String, pictura_core::Layer)>,
    /// Whether the live transform belongs to the Move tool's per-gesture
    /// controls box. Such a session is never modal and does not lock edits.
    pub(super) transform_controls: bool,
    pub(super) gpu_compute: bool,
    pub(super) color_policy: pictura_codec::Policy,
    pub(super) cmyk_policy: pictura_codec::Policy,
    pub(super) gray_policy: pictura_codec::Policy,
    pub(super) working_cmyk: Vec<u8>,
    pub(super) working_gray: Vec<u8>,
    pub(super) working_spot: Vec<u8>,
    pub(super) conversion_options: pictura_codec::ConversionOptions,
    pub(super) ask_mismatch_open: bool,
    pub(super) ask_missing_open: bool,
    pub(super) picker_choice: i32,
    pub(super) open_policy_override: Option<pictura_codec::Policy>,
    /// The last Embed Color Profile choice accepted for this document.
    pub(super) save_embed_profile: Option<bool>,
    /// The raster format options the next save of this document uses, set by the
    /// per-format options dialog (`save_format.rs`); `None` uses the defaults.
    pub(super) save_raster_options: Option<super::save_format::SaveRasterOptions>,
    /// Typed Save As kind and options for the engine writers.
    pub(super) save_options: Option<super::save_format::SaveSettings>,
    pub(super) save_transient_options: Option<super::save_format::SaveSettings>,
    /// The GIF palette settings the next GIF save of this document uses.
    pub(super) save_gif_options: Option<super::save_format::SaveGifOptions>,
    /// Outstanding display damage; the canvas redraws the region `take` reports.
    /// No longer consumed by present: it keys on [`Self::canvas_revision`].
    pub(super) damage: CanvasDamage,
    /// Non-consuming revision of the displayed canvas pixels, bumped whenever
    /// `image` or the pyramid is rebuilt. Lets the shell cache without draining
    /// the damage account before `image` reads it.
    pub(super) canvas_revision: u64,
    pub(super) hdr_merged_current: bool,
    pub(super) jpeg2000_native_current: bool,
    pub(super) jpeg2000_native_history_ids: Vec<u64>,
    pub(super) hdr_merged_history_ids: Vec<u64>,
    pub(super) hdr_preview_draft: Option<(u64, pictura_codec::hdr_preview::PreviewOptions)>,
    /// Bumped when the level-0 frame is rebuilt whole **or the canvas display
    /// source changes** (mask solo enter/exit); a region change always reaches
    /// the shell as a `region_damaged`. A shell whose copy of the frame carries
    /// this revision needs no full image on `changed`.
    pub(super) frame_revision: u64,
    /// The interactive render session: the preview backdrop and reduced document.
    pub(super) render_session: pictura_render::RenderSession,
    /// The composite below a painted root layer, shared with the tile worker
    /// so a stroke's refreshes reuse it (#1944).
    pub(super) stroke_backdrop: std::sync::Arc<std::sync::Mutex<pictura_render::StrokeBackdrop>>,
    /// The painted root layer the backdrop serves, while a stroke is live and
    /// through its commit.
    pub(super) backdrop_resume: Option<usize>,
    /// The backdrop budget Memory Usage asked for when the stroke armed,
    /// applied whenever the backdrop is next locked.
    pub(super) backdrop_budget: usize,
    /// The live display-only preview, if one is in progress.
    pub(super) display_preview: Option<super::display_preview::DisplayPreview>,
    /// The view-pyramid level and document rectangle the canvas last presented.
    pub(super) presented_level: i32,
    pub(super) presented_rect: PsdRect,
    /// Bumped by every committed edit, undo/redo, and non-display preview, so
    /// the session drops a reduced document the gesture no longer matches.
    pub(super) non_preview_revision: u64,
    pub(super) type_outline_cache: RefCell<Option<TypeOutlineCache>>,
    /// The canvas display as a tile pyramid: the composite's tiles and, while
    /// a mask is soloed, the mask's (#1216). No full-resolution frame is kept.
    pub(super) tiles: super::tiles::DisplayTiles,
    /// Quick Compare's before image: the document as this view received it.
    pub(super) compare_baseline: Option<super::tiles::quick_compare::Baseline>,
    /// The Move commit's composite waiting for its worker (#1157).
    pub(super) deferred_composite: Option<DeferredComposite>,
    /// The job the QObject spawns after the transaction returns.
    pub(super) pending_move_job: Option<super::impl_core::CompositeJob>,
    /// The transform engine running on a worker, if any.
    pub(super) deferred_transform: Option<DeferredTransform>,
    /// Test seam: hold a started transform engine for this many milliseconds.
    pub(super) transform_delay_for_test: u64,
    /// A whole-document command running as a job (#1278).
    pub(super) document_jobs: super::impl_core::DocumentJobs,
    /// Numbers each deferred Move composite, so a superseded result is
    /// recognised.
    pub(super) composite_generation: u64,
    /// Test seam: hold a started Move composite's result for this many
    /// milliseconds.
    pub(super) move_composite_delay_for_test: u64,
    /// The Ruler tool's measuring line: view state, never saved or undone.
    pub(super) ruler: Option<pictura_core::Ruler>,
    /// The filter dialog's reduced copy of the canvas.
    pub(super) canvas_proxy: Option<CanvasProxy>,
    /// Filter work running on worker threads (`filter_tools::jobs`).
    pub(super) filter_jobs: super::filter_tools::jobs::FilterJobs,
    pub(super) clone_overlay_jobs: super::paint_tools::clone_overlay::OverlayJobs,
    /// The Auto-Blend Layers worker (`auto_blend`).
    pub(super) auto_blend: super::auto_blend::AutoBlendJob,
    /// The Auto-Align Layers worker (`auto_align`).
    pub(super) auto_align: super::auto_align::AutoAlignJob,
    /// The Histogram panel's worker (`image_adjust::histogram`).
    pub(super) histogram: super::image_adjust::HistogramJob,
    /// The last committed filter's kind and slot values, for Last Filter and
    /// Last Filter Settings.
    pub(super) last_filter: Option<(String, Vec<f64>)>,
    /// The Smart Filter being re-edited, `(layer path, index)`: its dialog
    /// previews the chain up to it and OK replaces it in place.
    pub(super) smart_filter_edit: Option<(String, usize)>,
    /// Why the most recent filter apply/preview was refused, for surfacing the
    /// failure to the user. Cleared at the start of every attempt.
    pub(super) filter_error: Option<String>,
    /// Layers Panel Options: name a duplicate `"<name> copy"` (CS6 "Add copy to
    /// Copied Layers and Groups", default on).
    pub(super) add_copy: bool,
    /// Layers Panel Options: a fill layer created with an active selection
    /// takes that selection as a layer mask (CS6 "Use Default Masks on Fill
    /// Layers", default on).
    pub(super) use_default_masks: bool,
    /// Adjustments panel menu: a new adjustment layer receives a mask (CS6
    /// "Add Mask by Default", default on).
    pub(super) add_mask_by_default: bool,
    /// The Copy Shape Attributes clipboard: the last shape layer's fill and
    /// stroke, pasted onto another shape layer. Session state, never saved.
    pub(super) shape_attributes: Option<pictura_render::ShapeAttributes>,
    /// The native save worker in flight, if any (`impl_core/save_jobs.rs`).
    pub(super) save_job: Option<super::impl_core::save_jobs::SaveJob>,
    pub(super) last_native_save: super::impl_core::save_jobs::ffi::NativeSaveResult,
    pub(super) save_fault_for_test: i32,
    /// Test seam: hold a started save's completion for this many milliseconds.
    pub(super) save_delay_for_test: u64,
    pub(super) save_sync_failure_for_test: bool,
    /// The adjustment dialog's worker jobs (`image_adjust/jobs.rs`).
    pub(super) adjust_jobs: super::image_adjust::jobs::AdjustJobs,
    /// Set when a loading tab's open is cancelled; the worker's queued result
    /// is dropped instead of applied (`open_jobs`).
    pub(super) open_cancelled: bool,
    /// The id of the latest open request. A result from an earlier request is
    /// stale: it must not install over a newer document (`open_jobs`).
    pub(super) open_request: u64,
    /// Test seam: hold a started open's completion for this many milliseconds.
    pub(super) open_delay_for_test: u64,
    /// The Warp Text dialog's layer path and that layer as it was before the
    /// dialog's first preview, which Cancel puts back.
    pub(super) warp_text_original: Option<(String, pictura_core::Layer)>,
}

impl Default for PictureViewRust {
    fn default() -> Self {
        Self {
            session: Default::default(),
            history_allow_non_linear: false,
            history_visibility_undoable: false,
            history_auto_snapshot_on_save: false,
            pending_vector_place: None,
            pending_raw: None,
            vector_place_result: VectorPlaceResult::Pending,
            proof: Default::default(),
            proof_preview: RefCell::new(None),
            gamut_warning: Default::default(),
            gamut_check: OnceCell::new(),
            selection_contour_cache: RefCell::new(None),
            selection_contour_computes: Cell::new(0),
            selection_bounds_cache: Cell::new(None),
            selection_bounds_computes: Cell::new(0),
            selection_count_cache: Cell::new(None),
            path: None,
            layer_target: LayerTarget::default(),
            path_on_layer: false,
            path_selection_focus: false,
            path_drag_damage: None,
            active_path: super::paths::ActivePath::Work,
            layer_path_editing: None,
            path_mirror: None,
            mirrored_subpath: None,
            source_format: "psd".to_string(),
            interop: None,
            mask_edit_target: None,
            active_channel: None,
            mask_solo: None,
            mask_overlay: None,
            mask_display: (0xFFFF_0000, 50),
            mask_overlay_revision: 0,
            isolation: None,
            expanded_groups: Vec::new(),
            move_base: None,
            color_range_preview: None,
            move_view: None,
            move_blend: None,
            move_view_pixels: Default::default(),
            move_base_origin: None,
            move_layer: None,
            transform_preview_level: 0,
            move_x: 0,
            move_y: 0,
            move_above: None,
            move_above_origin: None,
            move_above_scale: 1,
            move_above_presented: None,
            move_layer_offset: (0, 0),
            move_opacity: 0,
            move_prepared_revision: 0,
            move_prepared_layer: String::new(),
            move_prepared_union: None,
            move_preview_cache_hit: false,
            move_drag_active: false,
            lazy_move_pending: false,
            mask_move_baseline: None,
            transform_controls: false,
            variables_dialog: None,
            variable_export: None,
            gpu_compute: true,
            color_policy: pictura_codec::Policy::Preserve,
            cmyk_policy: pictura_codec::Policy::Preserve,
            gray_policy: pictura_codec::Policy::Preserve,
            working_cmyk: pictura_codec::Profile::coated_cmyk().to_icc(),
            working_gray: pictura_codec::Profile::gray_gamma22().to_icc(),
            working_spot: pictura_codec::Profile::dot_gain(20.0).to_icc(),
            conversion_options: pictura_codec::ConversionOptions::default(),
            ask_mismatch_open: false,
            ask_missing_open: false,
            picker_choice: 0,
            open_policy_override: None,
            save_embed_profile: None,
            save_raster_options: None,
            save_options: None,
            save_transient_options: None,
            save_gif_options: None,
            damage: CanvasDamage::default(),
            canvas_revision: 0,
            hdr_merged_current: false,
            jpeg2000_native_current: false,
            jpeg2000_native_history_ids: Vec::new(),
            hdr_merged_history_ids: Vec::new(),
            hdr_preview_draft: None,
            frame_revision: 0,
            render_session: pictura_render::RenderSession::default(),
            stroke_backdrop: Default::default(),
            backdrop_resume: None,
            backdrop_budget: pictura_render::DEFAULT_BACKDROP_BUDGET,
            display_preview: None,
            presented_level: 0,
            presented_rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 0,
                right: 0,
            },
            non_preview_revision: 0,
            type_outline_cache: RefCell::new(None),
            tiles: Default::default(),
            compare_baseline: None,
            deferred_composite: None,
            pending_move_job: None,
            composite_generation: 0,
            deferred_transform: None,
            transform_delay_for_test: 0,
            document_jobs: Default::default(),
            move_composite_delay_for_test: 0,
            ruler: None,
            canvas_proxy: None,
            filter_jobs: Default::default(),
            clone_overlay_jobs: Default::default(),
            auto_blend: Default::default(),
            auto_align: Default::default(),
            histogram: Default::default(),
            last_filter: None,
            smart_filter_edit: None,
            filter_error: None,
            add_copy: true,
            use_default_masks: true,
            add_mask_by_default: true,
            shape_attributes: None,
            save_job: None,
            last_native_save: Default::default(),
            save_fault_for_test: 0,
            save_delay_for_test: 0,
            save_sync_failure_for_test: false,
            adjust_jobs: Default::default(),
            open_cancelled: false,
            open_request: 0,
            open_delay_for_test: 0,
            warp_text_original: None,
        }
    }
}

impl PictureViewRust {
    /// Replace the target, clearing a mask edit target that named the previous
    /// active path.
    pub(super) fn set_layer_target(&mut self, target: crate::layer_target::LayerTarget) {
        // The mask target follows its layer: keep it whenever the new anchor is
        // that layer, even when the previous anchor was stale.
        let target_base = self
            .mask_edit_target
            .as_deref()
            .map(super::helpers::mask_target_base);
        if target_base != target.anchor() {
            self.mask_edit_target = None;
        }
        // A vector-mask row stands for its layer: CS6 drops it with the layer.
        if self.layer_target.single() != target.single() {
            if self.active_path == super::paths::ActivePath::VectorMask {
                self.active_path = super::paths::ActivePath::None;
            }
            self.layer_path_editing = None;
        }
        self.layer_target = target;
    }

    /// Select one layer while keeping the mask-edit invariant.
    pub(super) fn select_only_layer(&mut self, path: &str) {
        let mut target = self.layer_target.clone();
        target.select_only(path);
        self.set_layer_target(target);
    }
}

impl PictureViewRust {
    /// Drop every preview field a gesture draws with: the cached base and moving
    /// image, their origins and level, the above-layer overlay, the Move cache
    /// keys, mask-move baseline, and drag flag.
    ///
    /// One teardown for every ending: a cancel, a commit (changed, identity, or
    /// refused), a failed begin, a landed deferred commit, a smart-object commit,
    /// and a document replacement. The controls flag belongs to the transform
    /// lifecycle, not this field teardown; transform begin, commit, and cancel
    /// paths clear it.
    pub(in crate::cxxqt_object) fn clear_preview_overlay(&mut self) {
        self.move_base = None;
        self.move_base_origin = None;
        self.move_view = None;
        self.move_blend = None;
        self.move_view_pixels = Default::default();
        self.move_layer = None;
        self.transform_preview_level = 0;
        self.move_x = 0;
        self.move_y = 0;
        self.move_above = None;
        self.move_above_origin = None;
        self.move_above_scale = 1;
        self.move_above_presented = None;
        self.move_layer_offset = (0, 0);
        self.move_opacity = 0;
        self.move_prepared_revision = 0;
        self.move_prepared_layer.clear();
        self.move_prepared_union = None;
        self.move_preview_cache_hit = false;
        self.move_drag_active = false;
        self.mask_move_baseline = None;
    }
}
