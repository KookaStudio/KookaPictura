//! Smart Object previews built from a cached chain or a bounded staged copy.

use pictura_codec::FilterStep;
use pictura_core::{Document, FilterMask, PixelBuffer, PsdRect};
use pictura_render::{FilterProxy, PreparedSmartSource};

use super::super::state::PictureViewRust;
use super::canvas_proxy::pre_preview_sources;
use super::smart_apply::selection_mask;
use super::smart_source_cache::{SmartSourceCache, Target};

pub(super) fn smart_proxy_buffer(
    rust: &PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
    region: PsdRect,
    scale: f64,
) -> Option<PixelBuffer> {
    smart_proxy_with_budget(rust, steps, gallery, region, scale, usize::MAX)
}

pub(super) fn smart_proxy_with_budget(
    rust: &PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
    region: PsdRect,
    scale: f64,
    budget: usize,
) -> Option<PixelBuffer> {
    // The caller may be the UI thread, which must not decode.
    let (mut input, source) = SmartProxyInput::capture(rust)?;
    input.cold = None;
    render_smart_proxy(&input, &source, steps, gallery, region, scale, budget)
}

/// A snapshot of the view state that the bounded worker needs.
pub(super) struct SmartProxyInput {
    path: String,
    editing: Option<usize>,
    selection: Option<FilterMask>,
    cold: Option<(SmartSourceCache, Target)>,
    force_cold: bool,
}

impl SmartProxyInput {
    /// The state and the pre-preview document it describes. They are taken
    /// together because the target stamps the payload the document then shares.
    pub(super) fn capture(rust: &PictureViewRust) -> Option<(Self, Document)> {
        if rust.modal_transform_blocks_edit() || rust.document_job_pending() {
            return None;
        }
        let path = rust.layer_target.single()?;
        let editing = rust
            .filters
            .editing()
            .as_ref()
            .filter(|(p, _)| p == path)
            .map(|(_, i)| *i);
        let cold =
            Target::current(rust).map(|target| (rust.filter_jobs.smart_sources.clone(), target));
        let (source, _) = pre_preview_sources(rust)?;
        let input = Self {
            path: path.to_owned(),
            editing,
            selection: selection_mask(rust),
            cold,
            force_cold: rust.filter_jobs.force_cold_for_test,
        };
        Some((input, source))
    }
}

pub(super) fn render_smart_proxy(
    input: &SmartProxyInput,
    source: &Document,
    steps: &[FilterStep],
    gallery: bool,
    region: PsdRect,
    scale: f64,
    budget: usize,
) -> Option<PixelBuffer> {
    if budget == 0 {
        return None;
    }
    let path = input.path.as_str();
    let editing = input.editing;
    let region = region.clip_to(source.width, source.height)?;
    let scale = if scale.is_finite() && scale > 0.0 {
        scale.min(1.0)
    } else {
        1.0
    };
    let layer = pictura_render::resolve_path(source, path)?;
    let object = layer.smart_object()?;
    let end = editing.unwrap_or(object.smart_filters.len());
    if end > object.smart_filters.len()
        || object.smart_filters[..end]
            .iter()
            .any(|f| f.enabled && pictura_render::decode_smart_filter(f).is_none())
    {
        return None;
    }
    let record = if steps.is_empty() {
        None
    } else {
        Some(pictura_render::smart_filter_record(steps, gallery)?)
    };
    if !input.force_cold && editing.is_none() && input.selection.is_none() {
        let filters = steps
            .iter()
            .map(|step| {
                let slots =
                    pictura_filters::catalogue::scale_pixel_params(&step.kind, &step.slots, scale);
                super::super::filter_map::filter_from_kind_params(&step.kind, &slots)
            })
            .collect::<Option<Vec<_>>>()?;
        let apron = filters
            .iter()
            .map(|filter| filter.preview_apron())
            .fold(0i32, i32::saturating_add);
        let expanded = PsdRect {
            top: region.top.saturating_sub(apron),
            left: region.left.saturating_sub(apron),
            bottom: region.bottom.saturating_add(apron),
            right: region.right.saturating_add(apron),
        }
        .clip_to(source.width, source.height)?;
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: source.height as i32,
            right: source.width as i32,
        };
        // Spatially anchored or seeded filters need whole-layer coordinates.
        let local = steps.iter().all(|step| step.kind == "gaussian-blur");
        let aligned = (scale == 1.0 || expanded == region) && (expanded == whole || local);
        if aligned
            && sampling_is_bounded(expanded, expanded, scale)
            && FilterProxy::smart_cached_allowed(source, path, expanded, budget)
        {
            if let Some(image) = FilterProxy::render_cached_smart(
                source, path, expanded, scale, &filters, false, budget,
            ) {
                if let Some(cropped) = crop(&image, expanded, region, scale) {
                    return Some(cropped);
                }
            }
        }
    }
    let whole = PsdRect {
        top: 0,
        left: 0,
        bottom: source.height as i32,
        right: source.width as i32,
    };
    if !sampling_is_bounded(whole, region, scale) {
        return None;
    }
    let prepared = if !input.force_cold && FilterProxy::smart_stage_allowed(source, path, budget) {
        None
    } else {
        let (cache, target) = input.cold.as_ref()?;
        let job = FilterProxy::cold_smart_source(source, path, budget)?;
        Some(cache.get_or_decode(target, || job.decode(source))?)
    };
    let mut staged = source.clone();
    let selection = if editing.is_none() {
        input.selection.clone()
    } else {
        None
    };
    let target = pictura_render::resolve_path_mut(&mut staged, path)?;
    pictura_codec::edit_layer(target, |parts| {
        let so = parts.smart_object.as_mut().expect("smart target");
        if let Some(index) = editing {
            so.smart_filters.truncate(index);
        }
        if let Some(record) = record {
            so.smart_filters.push(record);
            if so.filter_mask.is_none() && selection.is_some() {
                so.filter_mask = selection;
                so.filter_mask_enabled = true;
                so.filter_mask_extend_with_white = false;
            }
        }
    });
    staged_preview(
        staged,
        path,
        region,
        scale,
        budget,
        editing.is_some(),
        prepared.as_deref(),
    )
}

fn staged_preview(
    mut doc: Document,
    path: &str,
    region: PsdRect,
    scale: f64,
    budget: usize,
    unfiltered_prefix: bool,
    prepared: Option<&PreparedSmartSource<'static>>,
) -> Option<PixelBuffer> {
    let composite = if let Some(source) = prepared {
        FilterProxy::render_staged_prepared_smart(&mut doc, path, budget, unfiltered_prefix, source)
    } else {
        FilterProxy::render_staged_smart(&mut doc, path, budget, unfiltered_prefix)
    }?;
    doc.layers = pictura_core::LayerStack::default();
    doc.composite.replace(composite).ok()?;
    let reduced = FilterProxy::new(&doc, None, region, scale)?.into_document();
    Some(reduced.composite.buffer().clone())
}

fn crop(image: &PixelBuffer, source: PsdRect, region: PsdRect, scale: f64) -> Option<PixelBuffer> {
    let x = ((region.left - source.left) as f64 * scale).round() as usize;
    let y = ((region.top - source.top) as f64 * scale).round() as usize;
    let w = ((region.right - source.left) as f64 * scale).round() as usize - x;
    let h = ((region.bottom - source.top) as f64 * scale).round() as usize - y;
    if w == 0 || h == 0 || x + w > image.width as usize || y + h > image.height as usize {
        return None;
    }
    let mut out = PixelBuffer::new(w as u32, h as u32, image.channels);
    let source_plane = image.pixel_count();
    let dest_plane = out.pixel_count();
    for c in 0..image.channels as usize {
        for row in 0..h {
            let from = c * source_plane + (y + row) * image.width as usize + x;
            let to = c * dest_plane + row * w;
            out.data[to..to + w].copy_from_slice(&image.data[from..from + w]);
        }
    }
    Some(out)
}

// Box reduction reads the input footprint, so reject work far beyond the pane.
fn sampling_is_bounded(input: PsdRect, output: PsdRect, scale: f64) -> bool {
    let input_pixels = f64::from(input.width()) * f64::from(input.height());
    let output_pixels = (f64::from(output.width()) * scale).ceil().max(1.0)
        * (f64::from(output.height()) * scale).ceil().max(1.0);
    input_pixels <= output_pixels * 16.0
}
