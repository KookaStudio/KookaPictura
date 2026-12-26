mod domains;
use super::pdf_export::import::ffi::VectorPlaceResult;
use crate::layer_target::LayerTarget;
use pictura_core::PsdRect;
use pictura_render::CanvasDamage;
use std::cell::RefCell;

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
    pub(super) preferences: domains::ViewPreferences,
    pub(super) placement: domains::VectorPlacement,
    pub(super) opening: domains::OpenState,
    pub(super) variables: super::variables::VariableJobs,
    pub(super) proofing: super::proofing::ProofSession,
    pub(super) selection_cache: super::selection_move::SelectionState,
    pub(super) path: Option<String>,
    /// The selected layer paths and the active path. The shared resolver turns
    /// this into the single tool-edit target.
    pub(super) layer_target: LayerTarget,
    pub(super) paths: domains::PathState,
    /// Output format remembered from the import source, used to preselect the
    /// Save As filter: a lowercased extension (`"png"`) or `"psd"` when native.
    pub(super) source_format: String,
    pub(super) interop: Option<crate::gpu::InteropState>,
    pub(super) layers: domains::LayerViewState,
    pub(super) mask_display: domains::MaskDisplay,
    pub(super) movement: super::impl_transform::MoveSession,
    pub(super) gpu_compute: bool,
    pub(super) colors: domains::ColorPreferences,
    pub(super) save: super::save_format::SaveState,
    /// Outstanding display damage; the canvas redraws the region `take` reports.
    /// No longer consumed by present: it keys on [`Self::canvas_revision`].
    pub(super) damage: CanvasDamage,
    /// Non-consuming revision of the displayed canvas pixels, bumped whenever
    /// `image` or the pyramid is rebuilt. Lets the shell cache without draining
    /// the damage account before `image` reads it.
    pub(super) canvas_revision: u64,
    pub(super) native_pixels: domains::NativePixels,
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
    pub(super) deferred: super::impl_core::DeferredJobs,
    pub(super) injection: domains::JobInjection,
    /// A whole-document command running as a job (#1278).
    pub(super) document_jobs: super::impl_core::DocumentJobs,
    pub(super) tools: domains::ToolState,
    pub(super) filters: domains::FilterSession,
    /// Filter work running on worker threads (`filter_tools::jobs`).
    pub(super) filter_jobs: super::filter_tools::jobs::FilterJobs,
    pub(super) clone_overlay_jobs: super::paint_tools::clone_overlay::OverlayJobs,
    /// The Auto-Blend Layers worker (`auto_blend`).
    pub(super) auto_blend: super::auto_blend::AutoBlendJob,
    /// The Auto-Align Layers worker (`auto_align`).
    pub(super) auto_align: super::auto_align::AutoAlignJob,
    /// The Histogram panel's worker (`image_adjust::histogram`).
    pub(super) histogram: super::image_adjust::HistogramJob,
    pub(super) native_save: super::impl_core::save_jobs::NativeSaveState,
    /// The adjustment dialog's worker jobs (`image_adjust/jobs.rs`).
    pub(super) adjust_jobs: super::image_adjust::jobs::AdjustJobs,
}

impl Default for PictureViewRust {
    fn default() -> Self {
        Self {
            session: Default::default(),
            preferences: Default::default(),
            placement: Default::default(),
            opening: Default::default(),
            proofing: Default::default(),
            selection_cache: Default::default(),
            path: None,
            layer_target: LayerTarget::default(),
            paths: Default::default(),
            source_format: "psd".to_string(),
            interop: None,
            layers: Default::default(),
            mask_display: Default::default(),
            movement: Default::default(),
            variables: Default::default(),
            gpu_compute: true,
            colors: Default::default(),
            save: Default::default(),
            damage: CanvasDamage::default(),
            canvas_revision: 0,
            native_pixels: Default::default(),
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
            deferred: Default::default(),
            injection: Default::default(),
            document_jobs: Default::default(),
            tools: Default::default(),
            filters: Default::default(),
            filter_jobs: Default::default(),
            clone_overlay_jobs: Default::default(),
            auto_blend: Default::default(),
            auto_align: Default::default(),
            histogram: Default::default(),
            native_save: Default::default(),
            adjust_jobs: Default::default(),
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
            .layers
            .edit_target()
            .as_deref()
            .map(super::hit_testing::mask_target_base);
        if target_base != target.anchor() {
            self.layers.set_edit_target(None);
        }
        // A vector-mask row stands for its layer: CS6 drops it with the layer.
        if self.layer_target.single() != target.single() {
            self.paths.change_layer();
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
