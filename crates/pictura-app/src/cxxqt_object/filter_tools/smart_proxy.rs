//! Smart Object previews built from a cached chain or a bounded staged copy.

use pictura_codec::FilterStep;
use pictura_core::{Document, FilterMask, PixelBuffer, PsdRect};
use pictura_render::{ColdSmartSource, FilterProxy, PreparedSmartSource};

use super::super::state::PictureViewRust;
use super::canvas_proxy::pre_preview_sources;
use super::smart_source_job::Target;

enum Preview {
    Image(PixelBuffer),
    Prepare(ColdSmartSource),
}

#[derive(Default)]
struct Source<'a> {
    prepared: Option<&'a PreparedSmartSource<'static>>,
    force_cold: bool,
    allow_decode: bool,
}

pub(super) fn smart_proxy_buffer(
    rust: &PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
    region: PsdRect,
    scale: f64,
) -> Option<PixelBuffer> {
    let job = &rust.filter_jobs.smart_source;
    let prepared = Target::current(rust).and_then(|target| job.prepared_for(&target));
    let mode = Source {
        prepared,
        force_cold: job.force_cold,
        allow_decode: false,
    };
    if let Preview::Image(buffer) =
        build_preview(rust, steps, gallery, region, scale, usize::MAX, mode)?
    {
        return Some(buffer);
    }
    None
}

#[cfg(test)]
pub(super) fn smart_proxy_with_budget(
    rust: &PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
    region: PsdRect,
    scale: f64,
    budget: usize,
) -> Option<PixelBuffer> {
    if let Preview::Image(buffer) = build_preview(
        rust,
        steps,
        gallery,
        region,
        scale,
        budget,
        Source::default(),
    )? {
        return Some(buffer);
    }
    None
}

pub(super) fn smart_proxy_with_worker(
    rust: &mut PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
    region: PsdRect,
    scale: f64,
) -> Option<PixelBuffer> {
    let Some(target) = Target::current(rust) else {
        rust.filter_jobs.smart_source.discard();
        return None;
    };
    let prepared = rust.filter_jobs.smart_source.source(&target);
    let mode = Source {
        prepared: prepared.as_deref(),
        force_cold: rust.filter_jobs.smart_source.force_cold,
        allow_decode: true,
    };
    match build_preview(rust, steps, gallery, region, scale, usize::MAX, mode) {
        Some(Preview::Image(buffer)) => Some(buffer),
        Some(Preview::Prepare(job)) => {
            rust.filter_jobs.smart_source.request(target, job);
            None
        }
        None => {
            rust.filter_jobs.smart_source.discard();
            None
        }
    }
}

fn build_preview(
    rust: &PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
    region: PsdRect,
    scale: f64,
    budget: usize,
    mode: Source<'_>,
) -> Option<Preview> {
    if budget == 0 || rust.modal_transform_blocks_edit() || rust.document_job_pending() {
        return None;
    }
    let (source, _) = pre_preview_sources(rust)?;
    let path = rust.layer_target.single()?;
    let region = region.clip_to(source.width, source.height)?;
    let scale = if scale.is_finite() && scale > 0.0 {
        scale.min(1.0)
    } else {
        1.0
    };
    let editing = rust
        .smart_filter_edit
        .as_ref()
        .filter(|(p, _)| p == path)
        .map(|(_, i)| *i);
    let layer = pictura_render::resolve_path(&source, path)?;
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
    if !mode.force_cold && editing.is_none() && rust.session.selection.is_none() {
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
            && FilterProxy::smart_cached_allowed(&source, path, expanded, budget)
        {
            if let Some(image) = FilterProxy::render_cached_smart(
                &source, path, expanded, scale, &filters, false, budget,
            ) {
                if let Some(cropped) = crop(&image, expanded, region, scale) {
                    return Some(Preview::Image(cropped));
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
    let prepared = if !mode.force_cold && FilterProxy::smart_stage_allowed(&source, path, budget) {
        None
    } else if let Some(prepared) = mode.prepared {
        Some(prepared)
    } else if mode.allow_decode {
        return FilterProxy::cold_smart_source(&source, path, budget).map(Preview::Prepare);
    } else {
        return None;
    };
    let mut staged = source;
    let selection = if editing.is_none() {
        rust.session.selection.as_ref().map(|s| FilterMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: s.height as i32,
                right: s.width as i32,
            },
            data: s.data.clone(),
        })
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
        prepared,
    )
    .map(Preview::Image)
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
