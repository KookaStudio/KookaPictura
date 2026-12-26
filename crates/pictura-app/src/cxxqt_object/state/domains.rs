use super::{CanvasProxy, PendingVectorPlace, VectorPlaceResult};
use pictura_core::PsdRect;
#[derive(Default)]
pub(in crate::cxxqt_object) struct FilterSession {
    /// The filter dialog's reduced copy of the canvas.
    proxy: Option<CanvasProxy>,
    /// The last committed filter's kind and slot values, for Last Filter and
    /// Last Filter Settings.
    last: Option<(String, Vec<f64>)>,
    /// The Smart Filter being re-edited, `(layer path, index)`: its dialog
    /// previews the chain up to it and OK replaces it in place.
    editing: Option<(String, usize)>,
    /// Why the most recent filter apply/preview was refused, for surfacing the
    /// failure to the user. Cleared at the start of every attempt.
    error: Option<String>,
}
impl FilterSession {
    pub(in crate::cxxqt_object) fn proxy(&self) -> &Option<CanvasProxy> {
        &self.proxy
    }
    pub(in crate::cxxqt_object) fn set_proxy(&mut self, value: Option<CanvasProxy>) {
        self.proxy = value;
    }
    pub(in crate::cxxqt_object) fn last(&self) -> &Option<(String, Vec<f64>)> {
        &self.last
    }
    pub(in crate::cxxqt_object) fn set_last(&mut self, value: Option<(String, Vec<f64>)>) {
        self.last = value;
    }
    pub(in crate::cxxqt_object) fn editing(&self) -> &Option<(String, usize)> {
        &self.editing
    }
    pub(in crate::cxxqt_object) fn set_editing(&mut self, value: Option<(String, usize)>) {
        self.editing = value;
    }
    pub(in crate::cxxqt_object) fn error(&self) -> &Option<String> {
        &self.error
    }
    pub(in crate::cxxqt_object) fn set_error(&mut self, value: Option<String>) {
        self.error = value;
    }

    pub(in crate::cxxqt_object) fn reset_for_document(&mut self) {
        *self = Self {
            last: self.last.take(),
            ..Default::default()
        };
    }
}
#[derive(Default)]
pub(in crate::cxxqt_object) struct ToolState {
    /// The Ruler tool's measuring line: view state, never saved or undone.
    ruler: Option<pictura_core::Ruler>,
    note_options: Option<(String, [u8; 3])>,
    /// The Color Range dialog's display-only image-window preview, if any.
    color_range: Option<crate::cxxqt_object::color_range::ColorRangePreviewState>,
    /// The Warp Text dialog's layer path and that layer as it was before the
    /// dialog's first preview, which Cancel puts back.
    warp: Option<(String, pictura_core::Layer)>,
}
impl ToolState {
    pub(in crate::cxxqt_object) fn reset_for_document(&mut self) {
        *self = Self::default();
    }
    pub(in crate::cxxqt_object) fn note_options(&self) -> (&str, [u8; 3]) {
        self.note_options
            .as_ref()
            .map_or(("", [0xe8, 0xc0, 0x3a]), |(author, color)| {
                (author.as_str(), *color)
            })
    }

    pub(in crate::cxxqt_object) fn set_note_options(&mut self, author: String, color: [u8; 3]) {
        self.note_options = Some((author, color));
    }

    pub(in crate::cxxqt_object) fn ruler(&self) -> Option<pictura_core::Ruler> {
        self.ruler
    }
    pub(in crate::cxxqt_object) fn set_ruler(&mut self, value: Option<pictura_core::Ruler>) {
        self.ruler = value;
    }
    pub(in crate::cxxqt_object) fn color_range(
        &self,
    ) -> &Option<crate::cxxqt_object::color_range::ColorRangePreviewState> {
        &self.color_range
    }
    pub(in crate::cxxqt_object) fn set_color_range(
        &mut self,
        value: Option<crate::cxxqt_object::color_range::ColorRangePreviewState>,
    ) {
        self.color_range = value;
    }
    pub(in crate::cxxqt_object) fn warp(&self) -> &Option<(String, pictura_core::Layer)> {
        &self.warp
    }
    pub(in crate::cxxqt_object) fn set_warp(
        &mut self,
        value: Option<(String, pictura_core::Layer)>,
    ) {
        self.warp = value;
    }

    pub(in crate::cxxqt_object) fn ruler_mut(&mut self) -> Option<&mut pictura_core::Ruler> {
        self.ruler.as_mut()
    }
    pub(in crate::cxxqt_object) fn take_warp(&mut self) -> Option<(String, pictura_core::Layer)> {
        self.warp.take()
    }
    pub(in crate::cxxqt_object) fn take_color_range(
        &mut self,
    ) -> Option<crate::cxxqt_object::color_range::ColorRangePreviewState> {
        self.color_range.take()
    }
}
pub(in crate::cxxqt_object) struct PathState {
    /// The path calls edit the active shape layer's outline, not the Work
    /// Path (`paths.rs`).
    on_layer: bool,
    selection_focus: bool,
    /// The composite a live path drag on a shape layer has put off until its
    /// release: `Some(Some(rect))` to refresh, `Some(None)` to recomposite.
    drag_damage: Option<Option<PsdRect>>,
    /// The Paths panel row the path calls edit when not on a shape layer.
    active: crate::cxxqt_object::paths::ActivePath,
    /// The Pen's open subpath on a layer outline, `(layer path, subpath)`:
    /// the outline is rebuilt from the mask bytes, which keep no session.
    editing: Option<(String, usize)>,
    /// The Pen's live mirror (#691): the axis and the join tolerance in
    /// document pixels, as `path_set_mirror` last set them.
    mirror: Option<(pictura_core::path::MirrorAxis, f64)>,
    /// The subpath begun while the mirror was on; it is mirrored when it ends.
    mirrored_subpath: Option<usize>,
}
impl Default for PathState {
    fn default() -> Self {
        Self {
            on_layer: false,
            selection_focus: false,
            drag_damage: None,
            active: crate::cxxqt_object::paths::ActivePath::Work,
            editing: None,
            mirror: None,
            mirrored_subpath: None,
        }
    }
}
impl PathState {
    pub(in crate::cxxqt_object) fn start_subpath(&mut self, sp: usize) {
        self.mirrored_subpath = self.mirror.is_some().then_some(sp);
    }

    pub(in crate::cxxqt_object) fn reset_for_document(&mut self) {
        // The active tool owns focus across document changes.
        *self = Self {
            selection_focus: self.selection_focus,
            ..Self::default()
        };
    }
    pub(in crate::cxxqt_object) fn on_layer(&self) -> bool {
        self.on_layer
    }
    pub(in crate::cxxqt_object) fn set_on_layer(&mut self, value: bool) {
        self.on_layer = value;
    }
    pub(in crate::cxxqt_object) fn selection_focus(&self) -> bool {
        self.selection_focus
    }
    pub(in crate::cxxqt_object) fn set_selection_focus(&mut self, value: bool) {
        self.selection_focus = value;
    }
    #[cfg(test)]
    pub(in crate::cxxqt_object) fn drag_damage(&self) -> Option<Option<PsdRect>> {
        self.drag_damage
    }
    pub(in crate::cxxqt_object) fn set_drag_damage(&mut self, value: Option<Option<PsdRect>>) {
        self.drag_damage = value;
    }
    pub(in crate::cxxqt_object) fn active(&self) -> crate::cxxqt_object::paths::ActivePath {
        self.active
    }
    pub(in crate::cxxqt_object) fn set_active(
        &mut self,
        value: crate::cxxqt_object::paths::ActivePath,
    ) {
        self.active = value;
    }
    pub(in crate::cxxqt_object) fn editing(&self) -> &Option<(String, usize)> {
        &self.editing
    }
    pub(in crate::cxxqt_object) fn set_editing(&mut self, value: Option<(String, usize)>) {
        self.editing = value;
    }
    pub(in crate::cxxqt_object) fn mirror(&self) -> Option<(pictura_core::path::MirrorAxis, f64)> {
        self.mirror
    }
    pub(in crate::cxxqt_object) fn set_mirror(
        &mut self,
        value: Option<(pictura_core::path::MirrorAxis, f64)>,
    ) {
        self.mirror = value;
    }
    pub(in crate::cxxqt_object) fn mirrored_subpath(&self) -> Option<usize> {
        self.mirrored_subpath
    }
    pub(in crate::cxxqt_object) fn set_mirrored_subpath(&mut self, value: Option<usize>) {
        self.mirrored_subpath = value;
    }

    pub(in crate::cxxqt_object) fn change_layer(&mut self) {
        use crate::cxxqt_object::paths::ActivePath;
        if self.active == ActivePath::VectorMask {
            self.active = ActivePath::None;
        }
        self.editing = None;
    }
    pub(in crate::cxxqt_object) fn take_drag_damage(&mut self) -> Option<Option<PsdRect>> {
        self.drag_damage.take()
    }
}
#[derive(Default)]
pub(in crate::cxxqt_object) struct LayerViewState {
    /// The layer whose raster mask is the edit target, so the brush, fill, and
    /// filters write its coverage; `None` edits the layer's pixels.
    edit_target: Option<String>,
    /// The document extra channel an action is currently editing; `None` means
    /// the RGB composite/layer target.
    channel: Option<usize>,
    /// The layer whose raster mask is shown alone on the canvas (view-only, no
    /// history); `None` shows the composite. See `impl_core/display.rs`.
    solo: Option<String>,
    /// The layer whose mask is shown as the rubylith overlay, if any. View
    /// state: it never reaches the composite.
    overlay: Option<String>,
    /// The isolated set while the Layers panel's Selected filter is on: the
    /// panel paths Auto-Select may pick. `None` leaves Auto-Select unscoped.
    isolation: Option<Vec<String>>,
    /// The expanded group paths, per document.
    expanded: Vec<String>,
}
impl LayerViewState {
    pub(in crate::cxxqt_object) fn reset_for_document(&mut self) {
        *self = Self::default();
    }
    pub(in crate::cxxqt_object) fn edit_target(&self) -> &Option<String> {
        &self.edit_target
    }
    pub(in crate::cxxqt_object) fn set_edit_target(&mut self, value: Option<String>) {
        self.edit_target = value;
    }
    pub(in crate::cxxqt_object) fn channel(&self) -> Option<usize> {
        self.channel
    }
    pub(in crate::cxxqt_object) fn set_channel(&mut self, value: Option<usize>) {
        self.channel = value;
    }
    pub(in crate::cxxqt_object) fn solo(&self) -> &Option<String> {
        &self.solo
    }
    pub(in crate::cxxqt_object) fn set_solo(&mut self, value: Option<String>) {
        self.solo = value;
    }
    pub(in crate::cxxqt_object) fn overlay(&self) -> &Option<String> {
        &self.overlay
    }
    pub(in crate::cxxqt_object) fn set_overlay(&mut self, value: Option<String>) {
        self.overlay = value;
    }
    pub(in crate::cxxqt_object) fn isolation(&self) -> &Option<Vec<String>> {
        &self.isolation
    }
    pub(in crate::cxxqt_object) fn set_isolation(&mut self, value: Option<Vec<String>>) {
        self.isolation = value;
    }
    pub(in crate::cxxqt_object) fn expanded(&self) -> &[String] {
        &self.expanded
    }
    pub(in crate::cxxqt_object) fn set_expanded(&mut self, value: Vec<String>) {
        self.expanded = value;
    }
}
#[derive(Default)]
pub(in crate::cxxqt_object) struct JobInjection {
    /// Test seam: hold a started transform engine for this many milliseconds.
    transform_delay: u64,
    /// Test seam: hold a started Move composite's result for this many
    /// milliseconds.
    move_composite_delay: u64,
    save_fault: i32,
    /// Test seam: hold a started save's completion for this many milliseconds.
    save_delay: u64,
    save_sync_failure: bool,
    /// Test seam: hold a started open's completion for this many milliseconds.
    open_delay: u64,
}
impl JobInjection {
    pub(in crate::cxxqt_object) fn transform_delay(&self) -> u64 {
        self.transform_delay
    }
    pub(in crate::cxxqt_object) fn set_transform_delay(&mut self, value: u64) {
        self.transform_delay = value;
    }
    pub(in crate::cxxqt_object) fn move_composite_delay(&self) -> u64 {
        self.move_composite_delay
    }
    pub(in crate::cxxqt_object) fn set_move_composite_delay(&mut self, value: u64) {
        self.move_composite_delay = value;
    }
    pub(in crate::cxxqt_object) fn set_save_fault(&mut self, value: i32) {
        self.save_fault = value;
    }
    pub(in crate::cxxqt_object) fn save_delay(&self) -> u64 {
        self.save_delay
    }
    pub(in crate::cxxqt_object) fn set_save_delay(&mut self, value: u64) {
        self.save_delay = value;
    }
    pub(in crate::cxxqt_object) fn save_sync_failure(&self) -> bool {
        self.save_sync_failure
    }
    pub(in crate::cxxqt_object) fn set_save_sync_failure(&mut self, value: bool) {
        self.save_sync_failure = value;
    }
    pub(in crate::cxxqt_object) fn open_delay(&self) -> u64 {
        self.open_delay
    }
    pub(in crate::cxxqt_object) fn set_open_delay(&mut self, value: u64) {
        self.open_delay = value;
    }

    pub(in crate::cxxqt_object) fn take_save_fault(&mut self) -> i32 {
        std::mem::take(&mut self.save_fault)
    }
}
pub(in crate::cxxqt_object) struct ViewPreferences {
    /// History Options that affect capture: non-linear append, visibility
    /// states, and the automatic save snapshot.
    history_allow_non_linear: bool,
    history_visibility_undoable: bool,
    history_auto_snapshot_on_save: bool,
    /// Layers Panel Options: name a duplicate `"<name> copy"` (CS6 "Add copy to
    /// Copied Layers and Groups", default on).
    add_copy: bool,
    /// Layers Panel Options: a fill layer created with an active selection
    /// takes that selection as a layer mask (CS6 "Use Default Masks on Fill
    /// Layers", default on).
    use_default_masks: bool,
    /// Adjustments panel menu: a new adjustment layer receives a mask (CS6
    /// "Add Mask by Default", default on).
    add_mask_by_default: bool,
    /// The Copy Shape Attributes clipboard: the last shape layer's fill and
    /// stroke, pasted onto another shape layer. Session state, never saved.
    shape_attributes: Option<pictura_render::ShapeAttributes>,
}
impl Default for ViewPreferences {
    fn default() -> Self {
        Self {
            history_allow_non_linear: false,
            history_visibility_undoable: false,
            history_auto_snapshot_on_save: false,
            add_copy: true,
            use_default_masks: true,
            add_mask_by_default: true,
            shape_attributes: None,
        }
    }
}
impl ViewPreferences {
    pub(in crate::cxxqt_object) fn history_allow_non_linear(&self) -> bool {
        self.history_allow_non_linear
    }
    pub(in crate::cxxqt_object) fn set_history_allow_non_linear(&mut self, value: bool) {
        self.history_allow_non_linear = value;
    }
    pub(in crate::cxxqt_object) fn history_visibility_undoable(&self) -> bool {
        self.history_visibility_undoable
    }
    pub(in crate::cxxqt_object) fn set_history_visibility_undoable(&mut self, value: bool) {
        self.history_visibility_undoable = value;
    }
    pub(in crate::cxxqt_object) fn history_auto_snapshot_on_save(&self) -> bool {
        self.history_auto_snapshot_on_save
    }
    pub(in crate::cxxqt_object) fn set_history_auto_snapshot_on_save(&mut self, value: bool) {
        self.history_auto_snapshot_on_save = value;
    }
    pub(in crate::cxxqt_object) fn add_copy(&self) -> bool {
        self.add_copy
    }
    pub(in crate::cxxqt_object) fn set_add_copy(&mut self, value: bool) {
        self.add_copy = value;
    }
    pub(in crate::cxxqt_object) fn use_default_masks(&self) -> bool {
        self.use_default_masks
    }
    pub(in crate::cxxqt_object) fn set_use_default_masks(&mut self, value: bool) {
        self.use_default_masks = value;
    }
    pub(in crate::cxxqt_object) fn add_mask_by_default(&self) -> bool {
        self.add_mask_by_default
    }
    pub(in crate::cxxqt_object) fn set_add_mask_by_default(&mut self, value: bool) {
        self.add_mask_by_default = value;
    }
    pub(in crate::cxxqt_object) fn shape_attributes(
        &self,
    ) -> &Option<pictura_render::ShapeAttributes> {
        &self.shape_attributes
    }
    pub(in crate::cxxqt_object) fn set_shape_attributes(
        &mut self,
        value: Option<pictura_render::ShapeAttributes>,
    ) {
        self.shape_attributes = value;
    }
}
pub(in crate::cxxqt_object) struct VectorPlacement {
    pending: Option<PendingVectorPlace>,
    result: VectorPlaceResult,
}
impl Default for VectorPlacement {
    fn default() -> Self {
        Self {
            pending: None,
            result: VectorPlaceResult::Pending,
        }
    }
}
impl VectorPlacement {
    pub(in crate::cxxqt_object) fn reset_for_document(&mut self) {
        if self.pending.take().is_some() {
            self.result = VectorPlaceResult::Refused;
        }
    }

    pub(in crate::cxxqt_object) fn pending(&self) -> &Option<PendingVectorPlace> {
        &self.pending
    }
    pub(in crate::cxxqt_object) fn begin(&mut self, before: PendingVectorPlace) {
        self.pending = Some(before);
        self.result = VectorPlaceResult::Pending;
    }
    pub(in crate::cxxqt_object) fn result(&self) -> VectorPlaceResult {
        self.result
    }
    pub(in crate::cxxqt_object) fn set_result(&mut self, value: VectorPlaceResult) {
        self.result = value;
    }

    pub(in crate::cxxqt_object) fn take(&mut self) -> Option<PendingVectorPlace> {
        self.pending.take()
    }
}
#[derive(Default)]
pub(in crate::cxxqt_object) struct OpenState {
    /// A decoded camera raw file waiting for the Pictura Raw dialog (#400).
    raw: Option<Box<crate::cxxqt_object::open_jobs::PendingRaw>>,
    /// Set when a loading tab's open is cancelled; the worker's queued result
    /// is dropped instead of applied (`open_jobs`).
    cancelled: bool,
    /// The id of the latest open request. A result from an earlier request is
    /// stale: it must not install over a newer document (`open_jobs`).
    request: u64,
}
impl OpenState {
    pub(in crate::cxxqt_object) fn raw(
        &self,
    ) -> &Option<Box<crate::cxxqt_object::open_jobs::PendingRaw>> {
        &self.raw
    }
    pub(in crate::cxxqt_object) fn set_raw(
        &mut self,
        value: Option<Box<crate::cxxqt_object::open_jobs::PendingRaw>>,
    ) {
        self.raw = value;
    }
    pub(in crate::cxxqt_object) fn cancelled(&self) -> bool {
        self.cancelled
    }
    pub(in crate::cxxqt_object) fn set_cancelled(&mut self, value: bool) {
        self.cancelled = value;
    }
    pub(in crate::cxxqt_object) fn request(&self) -> u64 {
        self.request
    }

    pub(in crate::cxxqt_object) fn begin(&mut self) -> u64 {
        self.cancelled = false;
        self.request = self.request.wrapping_add(1);
        self.request
    }
    pub(in crate::cxxqt_object) fn raw_mut(
        &mut self,
    ) -> Option<&mut crate::cxxqt_object::open_jobs::PendingRaw> {
        self.raw.as_deref_mut()
    }
    pub(in crate::cxxqt_object) fn take_raw(
        &mut self,
    ) -> Option<Box<crate::cxxqt_object::open_jobs::PendingRaw>> {
        self.raw.take()
    }
}
pub(in crate::cxxqt_object) struct ColorPreferences {
    color_policy: pictura_codec::Policy,
    cmyk_policy: pictura_codec::Policy,
    gray_policy: pictura_codec::Policy,
    working_cmyk: Vec<u8>,
    working_gray: Vec<u8>,
    working_spot: Vec<u8>,
    conversion_options: pictura_codec::ConversionOptions,
    ask_mismatch_open: bool,
    ask_missing_open: bool,
    picker_choice: i32,
    open_policy_override: Option<pictura_codec::Policy>,
}
impl Default for ColorPreferences {
    fn default() -> Self {
        Self {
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
        }
    }
}
impl ColorPreferences {
    pub(in crate::cxxqt_object) fn color_policy(&self) -> pictura_codec::Policy {
        self.color_policy
    }
    pub(in crate::cxxqt_object) fn set_color_policy(&mut self, value: pictura_codec::Policy) {
        self.color_policy = value;
    }
    pub(in crate::cxxqt_object) fn cmyk_policy(&self) -> pictura_codec::Policy {
        self.cmyk_policy
    }
    pub(in crate::cxxqt_object) fn set_cmyk_policy(&mut self, value: pictura_codec::Policy) {
        self.cmyk_policy = value;
    }
    pub(in crate::cxxqt_object) fn gray_policy(&self) -> pictura_codec::Policy {
        self.gray_policy
    }
    pub(in crate::cxxqt_object) fn set_gray_policy(&mut self, value: pictura_codec::Policy) {
        self.gray_policy = value;
    }
    pub(in crate::cxxqt_object) fn working_cmyk(&self) -> &Vec<u8> {
        &self.working_cmyk
    }
    pub(in crate::cxxqt_object) fn set_working_cmyk(&mut self, value: Vec<u8>) {
        self.working_cmyk = value;
    }
    pub(in crate::cxxqt_object) fn working_gray(&self) -> &Vec<u8> {
        &self.working_gray
    }
    pub(in crate::cxxqt_object) fn set_working_gray(&mut self, value: Vec<u8>) {
        self.working_gray = value;
    }
    pub(in crate::cxxqt_object) fn set_working_spot(&mut self, value: Vec<u8>) {
        self.working_spot = value;
    }
    pub(in crate::cxxqt_object) fn conversion_options(&self) -> pictura_codec::ConversionOptions {
        self.conversion_options
    }
    pub(in crate::cxxqt_object) fn set_conversion_options(
        &mut self,
        value: pictura_codec::ConversionOptions,
    ) {
        self.conversion_options = value;
    }
    pub(in crate::cxxqt_object) fn ask_mismatch_open(&self) -> bool {
        self.ask_mismatch_open
    }
    pub(in crate::cxxqt_object) fn set_ask_mismatch_open(&mut self, value: bool) {
        self.ask_mismatch_open = value;
    }
    pub(in crate::cxxqt_object) fn ask_missing_open(&self) -> bool {
        self.ask_missing_open
    }
    pub(in crate::cxxqt_object) fn set_ask_missing_open(&mut self, value: bool) {
        self.ask_missing_open = value;
    }
    pub(in crate::cxxqt_object) fn picker_choice(&self) -> i32 {
        self.picker_choice
    }
    pub(in crate::cxxqt_object) fn set_picker_choice(&mut self, value: i32) {
        self.picker_choice = value;
    }
    pub(in crate::cxxqt_object) fn set_open_policy_override(
        &mut self,
        value: Option<pictura_codec::Policy>,
    ) {
        self.open_policy_override = value;
    }

    pub(in crate::cxxqt_object) fn take_override(&mut self) -> Option<pictura_codec::Policy> {
        self.open_policy_override.take()
    }
}
#[derive(Default)]
pub(in crate::cxxqt_object) struct NativePixels {
    merged: bool,
    jpeg2000: bool,
    merged_ids: Vec<u64>,
    jpeg2000_ids: Vec<u64>,
    draft: Option<(u64, pictura_codec::hdr_preview::PreviewOptions)>,
}
impl NativePixels {
    pub(in crate::cxxqt_object) fn reset_for_document(&mut self) {
        *self = Self::default();
    }
    pub(in crate::cxxqt_object) fn merged(&self) -> bool {
        self.merged
    }
    pub(in crate::cxxqt_object) fn set_merged(&mut self, value: bool) {
        self.merged = value;
    }
    pub(in crate::cxxqt_object) fn jpeg2000(&self) -> bool {
        self.jpeg2000
    }
    pub(in crate::cxxqt_object) fn set_jpeg2000(&mut self, value: bool) {
        self.jpeg2000 = value;
    }
    pub(in crate::cxxqt_object) fn draft(
        &self,
    ) -> Option<(u64, pictura_codec::hdr_preview::PreviewOptions)> {
        self.draft
    }
    pub(in crate::cxxqt_object) fn set_draft(
        &mut self,
        value: Option<(u64, pictura_codec::hdr_preview::PreviewOptions)>,
    ) {
        self.draft = value;
    }

    pub(in crate::cxxqt_object) fn record(&mut self, id: Option<u64>) {
        if self.jpeg2000 {
            self.jpeg2000_ids.extend(id);
        }
        if self.merged {
            self.merged_ids.extend(id);
        }
    }
    pub(in crate::cxxqt_object) fn restore(&mut self, id: Option<u64>) {
        self.jpeg2000 = id.is_some_and(|id| self.jpeg2000_ids.contains(&id));
        self.merged = id.is_some_and(|id| self.merged_ids.contains(&id));
    }
}

pub(in crate::cxxqt_object) struct MaskDisplay {
    options: (u32, u8),
    revision: u64,
}
impl Default for MaskDisplay {
    fn default() -> Self {
        Self {
            options: (0xFFFF_0000, 50),
            revision: 0,
        }
    }
}
impl MaskDisplay {
    pub(in crate::cxxqt_object) fn options(&self) -> (u32, u8) {
        self.options
    }
    pub(in crate::cxxqt_object) fn revision(&self) -> u64 {
        self.revision
    }
    pub(in crate::cxxqt_object) fn invalidate(&mut self) {
        self.revision = self.revision.wrapping_add(1);
    }
    pub(in crate::cxxqt_object) fn configure(&mut self, argb: u32, opacity: i32) {
        self.options = (argb | 0xFF00_0000, opacity.clamp(0, 100) as u8);
        self.invalidate();
    }
}
