//! Filters on a Smart Object become Smart Filters (#984): the Filter menu, the
//! Filter Gallery, Last Filter, and the control server append a generic
//! Smart Filter record instead of filtering the proxy, and the dialog previews
//! it by pushing the record onto the live chain. Lens Correction keeps its own
//! record, which a re-apply replaces so the dialog can re-edit it.
//! Image > Adjustments > Shadows/Highlights becomes a Smart Filter too (#996).

use core::pin::Pin;

use cxx_qt::CxxQtType;
use pictura_codec::FilterStep;
use pictura_core::{FilterMask, Layer, PsdRect, SmartFilter};
use pictura_filters::catalogue;
use pictura_render::Adjustment;

use super::super::document_session::{FilterPreview, PreviewBaseline, PreviewSource};
use super::super::geometry::layer_has_effects;
use super::super::qobject::PictureView;
use super::super::state::PictureViewRust;
use crate::cxxqt_object::edit::structural;

/// Whether the edit target is a Smart Object's pixels: one active layer
/// carrying a smart object, with no layer mask targeted. Linked and legacy
/// objects count, so the destructive paths refuse them.
pub(in crate::cxxqt_object) fn on_smart_object(rust: &PictureViewRust) -> bool {
    !crate::cxxqt_object::hit_testing::mask_editing(rust)
        && rust
            .session
            .doc
            .as_ref()
            .zip(rust.layer_target.single())
            .and_then(|(doc, path)| pictura_render::resolve_path(doc, path))
            .is_some_and(|layer| layer.smart_object().is_some())
}

/// The path of the embedded Smart Object a Smart Filter can attach to.
pub(in crate::cxxqt_object) fn smart_filter_target(rust: &PictureViewRust) -> Option<String> {
    if crate::cxxqt_object::hit_testing::mask_editing(rust) {
        return None;
    }
    let doc = rust.session.doc.as_ref()?;
    let path = rust.layer_target.single()?.to_string();
    pictura_render::can_replace_smart_object_contents(doc, &path).then_some(path)
}

/// Whether the Image > Adjustments `kind` applies to a Smart Object as a
/// Smart Filter, as CS6 offers for Shadows/Highlights and Variations.
pub(in crate::cxxqt_object) fn smart_adjustment_kind(kind: &str) -> bool {
    kind == pictura_render::AdjustmentKind::ShadowsHighlights.name() || kind == "variations"
}

/// The Smart Filter step of `adjustment`: local Shadows/Highlights or
/// Variations.
pub(in crate::cxxqt_object) fn adjustment_step(adjustment: &Adjustment) -> Option<FilterStep> {
    match adjustment {
        Adjustment::ShadowsHighlights(params) if params.local.is_some() => Some(FilterStep {
            kind: pictura_render::AdjustmentKind::ShadowsHighlights
                .name()
                .to_string(),
            slots: params.to_slots().to_vec(),
            resources: Vec::new(),
        }),
        Adjustment::Variations(params) => Some(FilterStep {
            kind: "variations".to_string(),
            slots: params.to_slots().to_vec(),
            resources: Vec::new(),
        }),
        _ => None,
    }
}

/// Why `kind` may not apply to the active Smart Object: a kind that cannot be
/// a Smart Filter (CS6 asks to rasterize first). `None` off a Smart Object.
pub(in crate::cxxqt_object) fn smart_refusal(kind: &str, rust: &PictureViewRust) -> Option<String> {
    if !on_smart_object(rust) || catalogue::smart_capable(kind) || smart_adjustment_kind(kind) {
        return None;
    }
    let label = catalogue::descriptor(kind).map_or(kind, |spec| spec.label);
    Some(format!(
        "Rasterize the Smart Object to apply {}",
        label.trim_end_matches('…').trim_end()
    ))
}

/// One step of `kind`: its full-resolution slots, the kind's defaults when
/// `params` is empty (a parameterless entry or the control server). Adaptive
/// Wide Angle's kept constraint set moves into the step's resources (its id
/// slot is written as 0: a stored record outlives the session's sets);
/// `None` when that set is no longer kept.
pub(in crate::cxxqt_object) fn single_step(kind: &str, params: &[f64]) -> Option<FilterStep> {
    let mut slots = if params.is_empty() {
        catalogue::descriptor(kind).map_or_else(Vec::new, |spec| spec.defaults())
    } else {
        super::super::filter_map::commit_params(kind, params)
    };
    let mut resources = Vec::new();
    if kind == "adaptive-wide-angle" {
        if let Some(id) = catalogue::descriptor(kind)?.value_mut(&mut slots, "constraints_id") {
            resources = super::adaptive_wide_angle::awa_constraint_records(id.max(0.0) as u32)?;
            *id = 0.0;
        }
    }
    Some(FilterStep {
        kind: kind.to_string(),
        slots,
        resources,
    })
}

pub(super) const UNKEPT: &str = "the filter's settings are no longer kept";

/// A gallery stack's steps: each kind takes the next `arity` slots.
pub(in crate::cxxqt_object) fn stack_steps(
    kinds: &[String],
    params: &[f64],
) -> Option<Vec<FilterStep>> {
    let mut at = 0;
    let mut steps = Vec::with_capacity(kinds.len());
    for kind in kinds {
        let arity = catalogue::arity(kind)?;
        steps.push(single_step(kind, params.get(at..at + arity)?)?);
        at += arity;
    }
    (at == params.len() && !steps.is_empty()).then_some(steps)
}

/// The record for `steps`, or `None` with the reason in `rust.filters.error()`.
fn record(rust: &mut PictureViewRust, steps: &[FilterStep], gallery: bool) -> Option<SmartFilter> {
    if let Some(reason) = steps.iter().find_map(|s| smart_refusal(&s.kind, rust)) {
        rust.filters.set_error(Some(reason));
        return None;
    }
    let record = pictura_render::smart_filter_record(steps, gallery);
    if record.is_none() {
        rust.filters.set_error(Some(
            "the filter is not recognised or its parameters are wrong".to_string(),
        ));
    }
    record
}

/// The selection as a document-sized filter mask.
pub(in crate::cxxqt_object) fn selection_mask(rust: &PictureViewRust) -> Option<FilterMask> {
    let selection = rust.session.selection.as_ref()?;
    Some(FilterMask {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: selection.height as i32,
            right: selection.width as i32,
        },
        data: selection.data.clone(),
    })
}

/// Match Deselect: clear the live selection and keep it for Reselect.
pub(in crate::cxxqt_object) fn clear_selection_after_smart_filter(rust: &mut PictureViewRust) {
    if let Some(previous) = rust.session.take_selection() {
        rust.session.deselected_selection = Some(previous);
    }
}

/// Returns the target path or records the refusal in `rust.filters.error()`
/// for linked or legacy objects, pending transforms and conflicting previews.
fn target(rust: &mut PictureViewRust) -> Option<String> {
    rust.filters.set_error(None);
    if rust.modal_transform_blocks_edit() {
        rust.filters
            .set_error(Some("a transform is pending".to_string()));
        return None;
    }
    let Some(path) = smart_filter_target(rust) else {
        rust.filters.set_error(Some(
            "the smart object is not directly editable".to_string(),
        ));
        return None;
    };
    if rust
        .session
        .live
        .filter_preview()
        .is_some_and(|p| p.layer_path != path)
        || rust.session.live.mask_filter_preview().is_some()
    {
        rust.filters.set_error(Some(
            "another layer has an open preview; cancel it first".to_string(),
        ));
        return None;
    }
    Some(path)
}

/// Put back an open preview on `path`; returns the rect it covered.
fn restore_preview(rust: &mut PictureViewRust, path: &str) -> Option<PsdRect> {
    let preview = rust
        .session
        .live
        .filter_preview()
        .is_some_and(|p| p.layer_path == path)
        .then(|| rust.session.live.take_filter_preview())
        .flatten()?;
    let layer = pictura_render::resolve_path_mut(rust.session.doc.as_mut()?, path)?;
    Some(preview.baseline.restore(layer))
}

/// The index of the Smart Filter being re-edited on `path`, if any.
fn edit_index(rust: &PictureViewRust, path: &str) -> Option<usize> {
    rust.filters
        .editing()
        .as_ref()
        .filter(|(p, _)| p == path)
        .map(|(_, i)| *i)
}

/// How a stored Smart Filter re-edits: 1 Camera Raw, 2 Lens Correction, 3 a
/// generic filter with a dialog, 4 a Filter Gallery stack, 5 an Image >
/// Adjustments dialog, 0 none (a filter with no dialog, or one this engine
/// does not model).
pub(in crate::cxxqt_object) fn edit_kind(filter: &SmartFilter) -> i32 {
    match filter.filter_id {
        pictura_codec::CAMERA_RAW_FILTER_ID => 1,
        pictura_codec::LENS_CORRECTION_FILTER_ID => 2,
        pictura_codec::PICTURA_FILTER_ID => match record_steps(filter) {
            Some((_, true)) => 4,
            Some((steps, false))
                if steps.len() == 1 && pictura_render::adjustment_step(&steps[0]).is_some() =>
            {
                5
            }
            Some((steps, false))
                if steps.len() == 1
                    && catalogue::descriptor(&steps[0].kind)
                        .is_some_and(|spec| !spec.params.is_empty()) =>
            {
                3
            }
            _ => 0,
        },
        _ => 0,
    }
}

/// A generic record's steps and gallery flag, when it decodes.
pub(in crate::cxxqt_object) fn record_steps(
    filter: &SmartFilter,
) -> Option<(Vec<FilterStep>, bool)> {
    (filter.filter_id == pictura_codec::PICTURA_FILTER_ID)
        .then(|| pictura_codec::decode_pictura_filter(&filter.options))
        .flatten()
}

/// Start re-editing the Smart Filter at `index` on the active Smart Object at
/// `path`: until [`edit_end`], previews show the chain up to that filter (the
/// filters stacked above it are not previewed) and a commit replaces it in
/// place. False when `path` is not the active embedded Smart Object or the
/// filter has no generic dialog.
pub(in crate::cxxqt_object) fn edit_begin(
    rust: &mut PictureViewRust,
    path: &str,
    index: usize,
) -> bool {
    let editable = smart_filter_target(rust).as_deref() == Some(path)
        && rust
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::resolve_path(doc, path))
            .and_then(|layer| layer.smart_object())
            .and_then(|so| so.smart_filters.get(index))
            .is_some_and(|filter| matches!(edit_kind(filter), 3..=5));
    if editable {
        rust.filters.set_editing(Some((path.to_string(), index)));
    }
    editable
}

/// End a re-edit started by [`edit_begin`].
pub(in crate::cxxqt_object) fn edit_end(rust: &mut PictureViewRust) {
    rust.filters.set_editing(None);
}

/// Preview `steps` as a Smart Filter on top of the active Smart Object's
/// chain: the layer is kept whole as the baseline, the record (and a mask from
/// the selection) is pushed onto the typed view only, and the compositor's
/// chain key re-renders it. While a filter is re-edited the record stands in
/// for it and the filters above it are left out, as CS6 does. Cancel restores
/// the layer.
pub(in crate::cxxqt_object) struct SmartPreviewPlan {
    path: String,
    record: SmartFilter,
    editing: Option<usize>,
    mask: Option<FilterMask>,
}

pub(in crate::cxxqt_object) fn prepare_preview(
    rust: &mut PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
) -> Option<SmartPreviewPlan> {
    if !rust.slot_allows(super::super::document_session::SessionKind::FilterPreview) {
        rust.filters
            .set_error(Some("another session is live".to_string()));
        return None;
    }
    let path = target(rust)?;
    let record = record(rust, steps, gallery)?;
    let editing = edit_index(rust, &path);
    let mask = selection_mask(rust).filter(|_| editing.is_none());
    Some(SmartPreviewPlan {
        path,
        record,
        editing,
        mask,
    })
}

impl SmartPreviewPlan {
    pub(in crate::cxxqt_object) fn apply(self, doc: &mut pictura_core::Document) -> Option<Layer> {
        let layer = pictura_render::resolve_path_mut(doc, &self.path)?;
        layer.smart_object()?;
        pictura_codec::edit_layer(layer, |parts| {
            let so = parts.smart_object.as_mut().expect("checked");
            if let Some(index) = self.editing {
                so.smart_filters.truncate(index);
            }
            so.smart_filters.push(self.record);
            if so.filter_mask.is_none() && self.mask.is_some() {
                so.filter_mask = self.mask;
                so.filter_mask_enabled = true;
                so.filter_mask_extend_with_white = false;
            }
        });
        Some(layer.clone())
    }
}

pub(in crate::cxxqt_object) fn smart_preview(
    rust: &mut PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
) -> Option<Option<PsdRect>> {
    let plan = prepare_preview(rust, steps, gallery)?;
    let source = match steps {
        [step] if pictura_render::adjustment_step(step).is_some() => PreviewSource::Adjustment,
        _ => PreviewSource::Filter,
    };
    let path = plan.path.clone();
    restore_preview(rust, &path);
    let original = pictura_render::resolve_path(rust.session.doc.as_ref()?, &path)?.clone();
    let layer = plan.apply(rust.session.doc.as_mut()?)?;
    let region = (!layer_has_effects(&layer)).then_some(layer.rect);
    rust.session.live.set_filter_preview(FilterPreview {
        layer_path: path,
        baseline: PreviewBaseline::Layer(Box::new(original)),
        rect: layer.rect,
        source,
    });
    Some(region)
}

/// Append `steps` as one Smart Filter to the active Smart Object (or, while a
/// filter is re-edited, replace it), putting an open preview back first.
/// Lens Correction attaches its own record, replacing an existing one.
pub(in crate::cxxqt_object) struct SmartCommitPlan {
    path: String,
    record: Option<SmartFilter>,
    editing: Option<usize>,
    mask: Option<FilterMask>,
    lens_slots: Vec<f64>,
}

pub(in crate::cxxqt_object) fn prepare_commit(
    rust: &mut PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
) -> Option<SmartCommitPlan> {
    let path = target(rust)?;
    let lens = !gallery && steps.len() == 1 && steps[0].kind == "lens-correction";
    let record = if lens {
        None
    } else {
        Some(record(rust, steps, gallery)?)
    };
    Some(SmartCommitPlan {
        editing: edit_index(rust, &path),
        mask: selection_mask(rust),
        lens_slots: if lens {
            steps[0].slots.clone()
        } else {
            Vec::new()
        },
        path,
        record,
    })
}

fn same_options(a: &pictura_core::Plane, b: &pictura_core::Plane) -> bool {
    if a.len() != b.len() {
        return false;
    }
    let job = pictura_core::job::current();
    let mut left = [0u8; 4096];
    let mut right = [0u8; 4096];
    for start in (0..a.len()).step_by(left.len()) {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return false;
        }
        let len = (a.len() - start).min(left.len());
        a.read_into(start, &mut left[..len]);
        b.read_into(start, &mut right[..len]);
        if left[..len] != right[..len] {
            return false;
        }
    }
    !job.as_ref().is_some_and(|job| job.cancelled())
}

impl SmartCommitPlan {
    pub(in crate::cxxqt_object) fn path(&self) -> &str {
        &self.path
    }

    pub(in crate::cxxqt_object) fn reuse_preview_record(&mut self, layer: &Layer) -> bool {
        let Some(expected) = &mut self.record else {
            return false;
        };
        let Some(preview) = layer.smart_object().and_then(|so| so.smart_filters.last()) else {
            return false;
        };
        if expected.filter_id != preview.filter_id
            || !same_options(&expected.options, &preview.options)
        {
            return false;
        }
        expected.options = preview.options.clone();
        true
    }

    pub(in crate::cxxqt_object) fn reuse_preview_prefix(
        &self,
        doc: &mut pictura_core::Document,
        preview: &Layer,
    ) {
        let Some(preview_so) = preview.smart_object() else {
            return;
        };
        let Some(layer) = pictura_render::resolve_path_mut(doc, &self.path) else {
            return;
        };
        pictura_codec::edit_layer(layer, |parts| {
            let Some(so) = parts.smart_object.as_mut() else {
                return;
            };
            for (stored, shown) in so.smart_filters.iter_mut().zip(&preview_so.smart_filters) {
                if stored.filter_id != shown.filter_id
                    || stored.enabled != shown.enabled
                    || !same_options(&stored.options, &shown.options)
                {
                    break;
                }
                stored.options = shown.options.clone();
            }
        });
    }

    pub(in crate::cxxqt_object) fn apply(self, doc: &mut pictura_core::Document) -> bool {
        match (self.record, self.editing) {
            (Some(record), Some(index)) => {
                pictura_render::replace_smart_filter_at(doc, &self.path, index, record)
            }
            (Some(record), None) => {
                pictura_render::apply_smart_filter(doc, &self.path, record, self.mask)
            }
            (None, _) => {
                pictura_render::apply_lens_correction(doc, &self.path, &self.lens_slots, self.mask)
            }
        }
    }
}

pub(in crate::cxxqt_object) fn smart_commit(
    rust: &mut PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
) -> bool {
    let Some(plan) = prepare_commit(rust, steps, gallery) else {
        return false;
    };
    restore_preview(rust, &plan.path);
    let Some(doc) = rust.session.doc.as_mut() else {
        return false;
    };
    let applied = plan.apply(doc);
    if applied {
        clear_selection_after_smart_filter(rust);
    } else {
        rust.filters
            .set_error(Some("the smart filter could not be applied".to_string()));
    }
    applied
}

/// Route a commit of `kind` on a Smart Object: `None` off one (the destructive
/// path runs), else whether it applied, recording `last_filter`.
pub(in crate::cxxqt_object) fn commit_kind(
    rust: &mut PictureViewRust,
    kind: &str,
    params: &[f64],
) -> Option<bool> {
    if !on_smart_object(rust) {
        return None;
    }
    let Some(step) = single_step(kind, params) else {
        rust.filters.set_error(Some(UNKEPT.to_string()));
        return Some(false);
    };
    let applied = smart_commit(rust, &[step], false);
    if applied {
        rust.filters
            .set_last(Some((kind.to_string(), params.to_vec())));
    }
    Some(applied)
}

/// What the active Smart Object covers on the canvas, for a damage-bounded
/// history state.
fn influence(rust: &PictureViewRust) -> Option<PsdRect> {
    let path = rust.layer_target.single()?;
    pictura_render::damage::influence(rust.session.doc.as_ref()?, path)
}

/// [`commit_kind`] plus one `label` history state.
pub(in crate::cxxqt_object) fn route_commit(
    view: Pin<&mut PictureView>,
    kind: &str,
    params: &[f64],
    label: &str,
) -> Option<bool> {
    let detail = crate::history_log::filter_detail(kind, params);
    commit_state(view, label, detail, |rust| commit_kind(rust, kind, params))
}

/// Run `commit` and, when it applied, record one `label` history state
/// bounded by what the Smart Object covers before and after. `None` when
/// `commit` declines (not a Smart Object).
fn commit_state(
    mut view: Pin<&mut PictureView>,
    label: &str,
    detail: Option<String>,
    commit: impl FnOnce(&mut PictureViewRust) -> Option<bool>,
) -> Option<bool> {
    let before = influence(view.rust());
    let applied = {
        let mut rust = view.as_mut().rust_mut();
        commit(&mut rust)?
    };
    if applied {
        let after = influence(view.rust());
        view.as_mut().edit(label, |rust| {
            rust.session.history_log_detail = detail;
            structural(before, after)
        });
    }
    Some(applied)
}

/// An Image > Adjustments commit on a Smart Object as one `label` state:
/// `None` off one (the destructive path runs), else whether it applied.
/// Last Filter is left alone: it repeats filters only.
pub(in crate::cxxqt_object) fn route_adjustment_commit(
    view: Pin<&mut PictureView>,
    adjustment: &Adjustment,
    label: &str,
) -> Option<bool> {
    commit_state(view, label, None, |rust| {
        commit_adjustment(rust, adjustment)
    })
}

/// Append `adjustment` to the active Smart Object as a Smart Filter (or
/// replace the one being re-edited): `None` off a Smart Object, else whether
/// it applied.
pub(in crate::cxxqt_object) fn commit_adjustment(
    rust: &mut PictureViewRust,
    adjustment: &Adjustment,
) -> Option<bool> {
    let step = adjustment_step_on_smart_object(rust, adjustment)?;
    Some(step.is_some_and(|step| smart_commit(rust, &[step], false)))
}

/// An Image > Adjustments preview on a Smart Object: `None` off one, else as
/// [`smart_preview`].
pub(in crate::cxxqt_object) fn preview_adjustment(
    rust: &mut PictureViewRust,
    adjustment: &Adjustment,
) -> Option<Option<Option<PsdRect>>> {
    let step = adjustment_step_on_smart_object(rust, adjustment)?;
    Some(step.and_then(|step| smart_preview(rust, &[step], false)))
}

/// Returns `None` off a Smart Object. An unsupported adjustment returns
/// `Some(None)` with the reason in `rust.filters.error()`.
fn adjustment_step_on_smart_object(
    rust: &mut PictureViewRust,
    adjustment: &Adjustment,
) -> Option<Option<FilterStep>> {
    if !on_smart_object(rust) {
        return None;
    }
    let step = adjustment_step(adjustment);
    if step.is_none() {
        rust.filters.set_error(Some(
            "Rasterize the Smart Object to apply the adjustment".to_string(),
        ));
    }
    Some(step)
}

/// A Filter Gallery stack on a Smart Object, as one "Filter Gallery" Smart
/// Filter: `None` off one, else whether the preview or commit applied.
pub(in crate::cxxqt_object) fn route_stack(
    mut view: Pin<&mut PictureView>,
    kinds: &[String],
    params: &[f64],
    commit: bool,
    label: &str,
) -> Option<bool> {
    if !on_smart_object(view.rust()) {
        return None;
    }
    let Some(steps) = stack_steps(kinds, params) else {
        view.as_mut().rust_mut().filters.set_error(Some(
            "the gallery stack has an unknown filter or wrong parameters".to_string(),
        ));
        return Some(false);
    };
    if commit {
        let before = influence(view.rust());
        let applied = {
            let mut rust = view.as_mut().rust_mut();
            smart_commit(&mut rust, &steps, true)
        };
        if applied {
            let after = influence(view.rust());
            view.as_mut().edit(label, |_| structural(before, after));
        }
        return Some(applied);
    }
    let region = {
        let mut rust = view.as_mut().rust_mut();
        smart_preview(&mut rust, &steps, true)
    };
    match region {
        Some(Some(rect)) => view.as_mut().refresh_region(rect),
        Some(None) => view.as_mut().recomposite(),
        None => return Some(false),
    }
    Some(true)
}

/// The kind's preview on a Smart Object: `None` off one, else as
/// [`smart_preview`].
pub(in crate::cxxqt_object) fn preview_kind(
    rust: &mut PictureViewRust,
    kind: &str,
    params: &[f64],
) -> Option<Option<Option<PsdRect>>> {
    if !on_smart_object(rust) {
        return None;
    }
    let Some(step) = single_step(kind, params) else {
        rust.filters.set_error(Some(UNKEPT.to_string()));
        return Some(None);
    };
    Some(smart_preview(rust, &[step], false))
}

#[cfg(test)]
mod tests;
#[cfg(test)]
mod tests_adjustment;
#[cfg(test)]
mod tests_variations;
