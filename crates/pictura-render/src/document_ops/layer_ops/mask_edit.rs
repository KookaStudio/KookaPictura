//! Editing a raster layer mask's coverage.
//!
//! The paint, fill, and filter engines edit a [`Layer`](pictura_core::Layer)'s
//! colour channels, so a mask is exposed as a standalone canvas-sized grayscale
//! document they can edit unchanged: [`mask_document`] builds it and
//! [`write_mask_back`] copies the result into the real mask. The document's
//! single layer is transparency-locked so opacity stays 255 while its colour
//! plane carries the coverage.

use pictura_core::{
    BitDepth, Channel, ColorMode, Coverage, Document, LayerMask, LockFlags, Plane, PsdRect,
};

use super::paths::{resolve_path, resolve_path_mut};

/// The owning layer path behind a synthetic Smart Filter mask target.
fn filter_mask_base(path: &str) -> Option<&str> {
    path.strip_suffix("/@sf")
}

/// A layer mask or Smart Filter mask at `path` as a [`LayerMask`] for coverage
/// reads and display. `None` when `path` carries neither mask.
pub fn mask_coverage_layer(doc: &Document, path: &str) -> Option<LayerMask> {
    if let Some(base) = filter_mask_base(path) {
        let object = resolve_path(doc, base)?.smart_object()?;
        let mask = object.filter_mask.as_ref()?;
        return Some(LayerMask {
            rect: mask.rect,
            default_color: if object.filter_mask_extend_with_white {
                255
            } else {
                0
            },
            data: Some(mask.data.clone()),
            ..Default::default()
        });
    }
    resolve_path(doc, path)?.mask.clone()
}

fn filter_mask_coverage(doc: &Document, base: &str, rect: PsdRect) -> Option<Plane<u8>> {
    let object = resolve_path(doc, base)?.smart_object()?;
    let mask = object.filter_mask.as_ref()?;
    let (mw, mh) = super::mask_domain::dimensions(mask.rect)?;
    let n = super::mask_domain::pixels(rect)?;
    if mask.data.len() != mw.checked_mul(mh)? {
        return None;
    }
    let job = pictura_core::job::current();
    let cancelled = || job.as_ref().is_some_and(|job| job.cancelled());
    if mask.rect == rect && mask.data.len() == n {
        return mask.data.clone_cancellable(cancelled);
    }
    let _held = super::mask_domain::reserve(n.checked_mul(2)?)?;
    let outside = if object.filter_mask_extend_with_white {
        255
    } else {
        0
    };
    let (width, height) = super::mask_domain::dimensions(rect)?;
    let mut out = Plane::filled_cancellable(width, height, 1, outside, cancelled)?;
    if let Some(hit) = mask.rect.intersect(rect) {
        copy_filter_mask_region(
            &mask.data,
            mask.rect,
            &mut out,
            rect,
            hit,
            "mask-target-convert",
        )?;
    }
    Some(out)
}

fn copy_filter_mask_region(
    source: &Plane<u8>,
    source_rect: PsdRect,
    target: &mut Plane<u8>,
    target_rect: PsdRect,
    region: PsdRect,
    stage: &'static str,
) -> Option<()> {
    let source_width = source_rect.width() as usize;
    let target_width = target_rect.width() as usize;
    let source_x = (region.left - source_rect.left) as usize;
    let target_x = (region.left - target_rect.left) as usize;
    let width = region.width() as usize;
    let job = pictura_core::job::current();
    let cancelled = || job.as_ref().is_some_and(|job| job.cancelled());
    const COPY_CHUNK: usize = 1024;
    for y in region.top..region.bottom {
        let source_y = (y - source_rect.top) as usize;
        let target_y = (y - target_rect.top) as usize;
        for offset in (0..width).step_by(COPY_CHUNK) {
            if cancelled() {
                return None;
            }
            let len = (width - offset).min(COPY_CHUNK);
            let from = source_x + offset;
            let to = target_x + offset;
            let row = source.row_span(source_y, from..from + len, source_width)?;
            target.write_rect_from(
                to..to + len,
                target_y..target_y + 1,
                target_width,
                row.as_ref(),
            );
        }
        if let Some(job) = &job {
            pictura_core::job::profile::checkpoint(job, stage, (y - region.top + 1) as u64);
        }
    }
    (!cancelled()).then_some(())
}

fn layer_mask_coverage(doc: &Document, path: &str, rect: PsdRect) -> Option<Plane<u8>> {
    let mask = resolve_path(doc, path)?.mask.as_ref()?;
    let n = super::mask_domain::pixels(rect)?;
    if mask
        .data
        .as_ref()
        .is_some_and(|data| Some(data.len()) != super::mask_domain::pixels(mask.rect))
    {
        return None;
    }
    if mask.rect == rect && mask.data.as_ref().is_some_and(|p| p.len() == n) {
        return Some(mask.data.as_ref()?.clone());
    }
    let _held = super::mask_domain::reserve(n.checked_mul(2)?)?;
    let mut out = super::mask_domain::allocate(n, 0)?;
    let w = doc.width as usize;
    let flat = out.as_mut_slice();
    let job = pictura_core::job::current();
    for y in 0..doc.height as usize {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        let row = flat.get_mut(y * w..(y + 1) * w)?;
        for (x, value) in row.iter_mut().enumerate() {
            if x.is_multiple_of(1024) && job.as_ref().is_some_and(|job| job.cancelled()) {
                return None;
            }
            *value = super::mask_domain::stored(mask, x as i32, y as i32);
        }
        if let Some(job) = &job {
            pictura_core::job::profile::checkpoint(job, "mask-target-convert", (y + 1) as u64);
        }
    }
    Some(out)
}

/// A layer's raster mask as a standalone document: `document` is a canvas-sized
/// grayscale image whose one layer's colour plane is the coverage, and `rect`
/// is the document-space editing window (the layer itself sits at the
/// origin, so mask-local edits map 1:1).
pub struct MaskDocument {
    pub document: Document,
    pub rect: PsdRect,
}

/// The mask of the layer at `path` as a grayscale document, or `None` without
/// a layer mask, for an empty document, or when the path does not
/// resolve. A data-less import retains its existing visible white coverage.
pub fn mask_document(doc: &Document, path: &str) -> Option<MaskDocument> {
    mask_document_coverage(doc, path)
}

/// Canvas-sized single-channel editing view, leaving retained storage untouched.
pub fn mask_document_coverage(doc: &Document, path: &str) -> Option<MaskDocument> {
    let job = pictura_core::job::current();
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return None;
    }
    let rect = super::mask_domain::canvas(doc)?;
    let coverage = match filter_mask_base(path) {
        Some(base) => filter_mask_coverage(doc, base, rect)?,
        None => layer_mask_coverage(doc, path, rect)?,
    };
    let mut document = Document::new(0, 0, ColorMode::Grayscale, BitDepth::Eight);
    document.width = doc.width;
    document.height = doc.height;
    document.layers = pictura_core::LayerStack::from_layers(vec![pictura_codec::layer_from_parts(
        pictura_core::LayerParts {
            name: "Mask".into(),
            rect,
            channels: vec![Channel {
                id: 0,
                data: coverage,
            }],
            lock: LockFlags::default().with(LockFlags::TRANSPARENCY, true),
            ..Default::default()
        },
    )]);
    Some(MaskDocument { document, rect })
}

/// Patch a canvas edit into retained mask storage; the region is document-space.
pub fn write_mask_back(
    doc: &mut Document,
    path: &str,
    edited: &Document,
    region: Option<PsdRect>,
) -> bool {
    let job = pictura_core::job::current();
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return false;
    }
    let Some(canvas) = super::mask_domain::canvas(doc) else {
        return false;
    };
    if edited.width != doc.width || edited.height != doc.height {
        return false;
    }
    let Some(source) = edited
        .layers
        .first()
        .and_then(|l| l.channels().iter().find(|c| c.id == 0))
    else {
        return false;
    };
    if Some(source.data.len()) != super::mask_domain::pixels(canvas) {
        return false;
    }
    let Some(region) = region.unwrap_or(canvas).intersect(canvas) else {
        return false;
    };
    if let Some(base) = filter_mask_base(path) {
        return write_filter_mask_back(doc, base, canvas, &source.data, region);
    }
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    let Some(mut pending) = super::mask_domain::prepare(layer, canvas, region) else {
        return false;
    };
    let w = canvas.width() as usize;
    for y in region.top..region.bottom {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return false;
        }
        let Some(row) = source.data.row(y as usize, w) else {
            return false;
        };
        for x in region.left..region.right {
            if ((x - region.left) & 1023) == 0 && job.as_ref().is_some_and(|job| job.cancelled()) {
                return false;
            }
            if pending.write(x, y, row[x as usize]).is_none() {
                return false;
            }
        }
        if let Some(job) = &job {
            pictura_core::job::profile::checkpoint(
                job,
                "mask-target-write",
                (y - region.top + 1) as u64,
            );
        }
    }
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return false;
    }
    pending.publish(layer);
    true
}

fn write_filter_mask_back(
    doc: &mut Document,
    base: &str,
    canvas: PsdRect,
    source: &Plane<u8>,
    region: PsdRect,
) -> bool {
    let Some(mask) = resolve_path(doc, base)
        .and_then(|layer| layer.smart_object())
        .and_then(|object| object.filter_mask.as_ref())
    else {
        return false;
    };
    let rect = if mask.data.is_empty() {
        region
    } else {
        region.union(mask.rect)
    };
    let Some((width, height)) = super::mask_domain::dimensions(rect) else {
        return false;
    };
    let Some(mut data) = filter_mask_coverage(doc, base, rect) else {
        return false;
    };
    let job = pictura_core::job::current();
    let cancelled = || job.as_ref().is_some_and(|job| job.cancelled());
    if data.tile_cancellable(width, height, cancelled) != Some(true)
        || copy_filter_mask_region(source, canvas, &mut data, rect, region, "mask-target-write")
            .is_none()
    {
        return false;
    }
    let Some(layer) = resolve_path_mut(doc, base) else {
        return false;
    };
    pictura_codec::edit_layer(layer, |parts| {
        let object = parts.smart_object.as_mut().expect("checked Smart Object");
        object.filter_mask = Some(pictura_core::FilterMask { rect, data });
    });
    true
}

/// Move document-sized selection coverage within a raster mask. Destinations
/// outside the canvas stay in retained storage; vacated samples blend toward
/// black. Duplicates preserve the source. Reads use the immutable source mask
/// so overlapping moves never feed on prior writes.
pub fn move_mask_selection_content(
    doc: &mut Document,
    path: &str,
    coverage: &Coverage,
    dx: i32,
    dy: i32,
    duplicate: bool,
    _background: u8,
) -> bool {
    if dx == 0 && dy == 0 {
        return false;
    }
    let Some(canvas) = super::mask_domain::canvas(doc) else {
        return false;
    };
    let Some(bounds) = coverage.covered_bounds(canvas) else {
        return false;
    };
    let Some(dest) = super::mask_domain::translated(bounds, dx, dy) else {
        return false;
    };
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    let Some(original) = layer.mask.clone() else {
        return false;
    };
    let Some(mut pending) = super::mask_domain::prepare(layer, canvas, dest) else {
        return false;
    };
    if !duplicate {
        for y in bounds.top..bounds.bottom {
            let row = coverage.row(bounds.left, y, bounds.width() as usize);
            for x in bounds.left..bounds.right {
                let selected = row[(x - bounds.left) as usize];
                if selected != 0
                    && pending
                        .write(
                            x,
                            y,
                            blend(0, selected, super::mask_domain::stored(&original, x, y)),
                        )
                        .is_none()
                {
                    return false;
                }
            }
        }
    }
    for y in bounds.top..bounds.bottom {
        let row = coverage.row(bounds.left, y, bounds.width() as usize);
        for x in bounds.left..bounds.right {
            let selected = row[(x - bounds.left) as usize];
            if selected == 0 {
                continue;
            }
            let (tx, ty) = (x + dx, y + dy);
            let under = super::mask_domain::stored(&pending.mask, tx, ty);
            let value = blend(super::mask_domain::stored(&original, x, y), selected, under);
            if pending.write(tx, ty, value).is_none() {
                return false;
            }
        }
    }
    pending.publish(layer);
    true
}

/// `top` over `bottom` with `alpha` (`0..=255`), in straight 8-bit coverage.
fn blend(top: u8, alpha: u8, bottom: u8) -> u8 {
    let top = u32::from(top);
    let alpha = u32::from(alpha);
    let bottom = u32::from(bottom);
    ((top * alpha + bottom * (255 - alpha) + 127) / 255) as u8
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::document_ops::layer_ops::tests::{doc_with, pixel_layer};
    use pictura_core::LayerMask;

    fn masked_doc() -> Document {
        let mut layer = pixel_layer("base", 4, 4, 40);
        layer.mask = Some(LayerMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 4,
                right: 4,
            },
            default_color: 255,
            disabled: false,
            flags: 0,
            data: Some(
                (0..16)
                    .map(|i| if i % 4 < 2 { 0u8 } else { 255 })
                    .collect::<Vec<_>>()
                    .into(),
            ),
            extra: Vec::new().into(),
            ..Default::default()
        });
        doc_with(vec![layer])
    }

    fn coverage(doc: &Document) -> Vec<u8> {
        doc.layers[0]
            .mask
            .as_ref()
            .unwrap()
            .data
            .as_ref()
            .unwrap()
            .to_vec()
    }

    fn filter_masked_doc() -> Document {
        let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
        assert!(crate::convert_to_smart_object(&mut doc, "0"));
        pictura_codec::edit_layer(resolve_path_mut(&mut doc, "0").unwrap(), |parts| {
            let object = parts.smart_object.as_mut().unwrap();
            object.filter_mask_enabled = true;
            object.filter_mask_extend_with_white = true;
            object.filter_mask = Some(pictura_core::FilterMask {
                rect: PsdRect {
                    top: 0,
                    left: 0,
                    bottom: 1,
                    right: 1,
                },
                data: vec![255].into(),
            });
        });
        doc
    }

    #[test]
    fn filter_mask_coverage_edits_and_writes_back() {
        let mut doc = filter_masked_doc();
        let mask = mask_document_coverage(&doc, "0/@sf").unwrap();
        assert_eq!(
            mask.rect,
            PsdRect {
                top: 0,
                left: 0,
                bottom: 4,
                right: 4
            }
        );
        let coverage = mask.document.layers[0].channels()[0].data.to_vec();
        assert!(
            coverage.iter().all(|&v| v == 255),
            "the 1×1 white mask extends everywhere"
        );

        let mut edited = mask.document;
        let channel = edited.layers[0]
            .channels_mut()
            .iter_mut()
            .find(|c| c.id == 0)
            .unwrap();
        let mut data = channel.data.to_vec();
        data[5] = 0;
        channel.data = data.into();
        let region = PsdRect {
            top: 1,
            left: 1,
            bottom: 2,
            right: 2,
        };
        assert!(write_mask_back(&mut doc, "0/@sf", &edited, Some(region)));
        let mask = resolve_path(&doc, "0")
            .unwrap()
            .smart_object()
            .unwrap()
            .filter_mask
            .as_ref()
            .unwrap();
        assert_eq!(mask.rect.width(), 2);
        assert_eq!(mask.rect.height(), 2);
        assert_eq!(mask.data.to_vec()[3], 0);
        assert_eq!(mask.data.to_vec()[0], 255);
        assert_eq!(
            mask_coverage_layer(&doc, "0/@sf").unwrap().data.unwrap()[3],
            0
        );
        assert!(
            mask_document_coverage(&doc, "0").is_none(),
            "not a layer mask target"
        );

        let mut edited = mask_document_coverage(&doc, "0/@sf").unwrap().document;
        let channel = edited.layers[0]
            .channels_mut()
            .iter_mut()
            .find(|c| c.id == 0)
            .unwrap();
        channel.data = vec![0u8; 16].into();
        assert!(write_mask_back(&mut doc, "0/@sf", &edited, Some(region)));
        let mask = resolve_path(&doc, "0")
            .unwrap()
            .smart_object()
            .unwrap()
            .filter_mask
            .as_ref()
            .unwrap();
        assert_eq!(mask.data.to_vec()[3], 0);
        assert_eq!(
            mask.data.to_vec()[0],
            255,
            "outside the region is unchanged"
        );
    }

    #[test]
    fn filter_mask_patch_preserves_retained_samples() {
        let mut doc = filter_masked_doc();
        let original_rect = PsdRect {
            top: 1,
            left: -1,
            bottom: 3,
            right: 2,
        };
        pictura_codec::edit_layer(resolve_path_mut(&mut doc, "0").unwrap(), |parts| {
            let object = parts.smart_object.as_mut().unwrap();
            object.filter_mask = Some(pictura_core::FilterMask {
                rect: original_rect,
                data: vec![111, 121, 131, 141, 151, 161].into(),
            });
        });

        let mut edited = mask_document_coverage(&doc, "0/@sf").unwrap().document;
        edited.layers[0].channels_mut()[0].data = vec![37; 16].into();
        let dirty = PsdRect {
            top: 2,
            left: 1,
            bottom: 3,
            right: 2,
        };

        assert!(write_mask_back(&mut doc, "0/@sf", &edited, Some(dirty)));
        let object = resolve_path(&doc, "0").unwrap().smart_object().unwrap();
        let mask = object.filter_mask.as_ref().unwrap();
        assert_eq!(mask.rect, original_rect);
        assert_eq!(mask.data.to_vec(), vec![111, 121, 131, 141, 151, 37]);

        let outside = PsdRect {
            top: 0,
            left: 3,
            bottom: 1,
            right: 4,
        };
        assert!(write_mask_back(&mut doc, "0/@sf", &edited, Some(outside)));
        let object = resolve_path(&doc, "0").unwrap().smart_object().unwrap();
        assert!(object.filter_mask_extend_with_white);
        let mask = object.filter_mask.as_ref().unwrap();
        assert_eq!(mask.rect, original_rect.union(outside));
        assert_eq!(
            mask.data.to_vec(),
            vec![255, 255, 255, 255, 37, 111, 121, 131, 255, 255, 141, 151, 37, 255, 255]
        );
    }

    #[test]
    fn cancelled_mask_conversion_and_writeback_preserve_coverage() {
        let mut doc = masked_doc();
        let before = coverage(&doc);
        let edited = mask_document(&doc, "0").unwrap().document;
        let job = pictura_core::job::JobProgress::new();
        job.cancel();
        pictura_core::job::scope(&job, || {
            assert!(mask_document(&doc, "0").is_none());
            assert!(!write_mask_back(&mut doc, "0", &edited, None));
        });
        assert_eq!(coverage(&doc), before);
    }

    #[test]
    fn mask_document_mirrors_the_coverage() {
        let doc = masked_doc();
        let mask = mask_document(&doc, "0").unwrap();
        assert_eq!(mask.rect, doc.layers[0].mask.as_ref().unwrap().rect);
        let red = mask.document.layers[0]
            .channels()
            .iter()
            .find(|c| c.id == 0)
            .unwrap();
        assert_eq!(red.data.as_slice(), coverage(&doc).as_slice());
        assert!(mask.document.layers[0]
            .lock
            .contains(LockFlags::TRANSPARENCY));
    }

    #[test]
    fn write_back_round_trips_and_limits_to_the_region() {
        let mut doc = masked_doc();
        let mut edited = mask_document(&doc, "0").unwrap().document;
        edited.layers[0]
            .channels_mut()
            .iter_mut()
            .find(|c| c.id == 0)
            .unwrap()
            .data = vec![7u8; 16].into();
        let region = PsdRect {
            top: 1,
            left: 1,
            bottom: 2,
            right: 2,
        };
        assert!(write_mask_back(&mut doc, "0", &edited, Some(region)));
        let cov = coverage(&doc);
        assert_eq!(cov[4 + 1], 7, "inside the region");
        assert_eq!(cov[0], 0, "outside keeps its value");
        assert_eq!(cov[3], 255, "outside keeps its value");

        assert!(write_mask_back(&mut doc, "0", &edited, None));
        assert!(coverage(&doc).iter().all(|&v| v == 7));
    }

    #[test]
    fn group_mask_round_trips_through_the_adapter() {
        use crate::document_ops::layer_ops::{add_layer_mask, LayerMaskKind};

        let mut doc = masked_doc();
        doc.layers[0].set_group_children(pictura_core::LayerStack::default());
        doc.layers[0].rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 0,
            right: 0,
        };
        doc.layers[0].mask = None;
        assert!(add_layer_mask(
            &mut doc,
            "0",
            LayerMaskKind::RevealAll,
            None
        ));
        let mut edited = mask_document(&doc, "0")
            .expect("group mask document")
            .document;
        edited.layers[0]
            .channels_mut()
            .iter_mut()
            .find(|c| c.id == 0)
            .unwrap()
            .data = vec![9u8; 16].into();
        assert!(write_mask_back(&mut doc, "0", &edited, None));
        assert!(coverage(&doc).iter().all(|&v| v == 9));
    }

    #[test]
    fn a_data_less_mask_materialises_from_its_default() {
        let mut doc = masked_doc();
        doc.layers[0].mask.as_mut().unwrap().data = None;
        let mut edited = mask_document(&doc, "0").unwrap().document;
        edited.layers[0]
            .channels_mut()
            .iter_mut()
            .find(|c| c.id == 0)
            .unwrap()
            .data = vec![9u8; 16].into();
        assert!(write_mask_back(&mut doc, "0", &edited, None));
        assert!(coverage(&doc).iter().all(|&v| v == 9));
    }

    #[test]
    fn a_coverage_document_is_single_channel() {
        let doc = masked_doc();
        let mask = mask_document_coverage(&doc, "0").unwrap();
        let layer = &mask.document.layers[0];
        assert_eq!(layer.channels().len(), 1, "one coverage channel");
        assert_eq!(layer.channels()[0].id, 0);
        assert_eq!(layer.channels()[0].data.len(), 16);
        assert_eq!(layer.channels()[0].data[0], 0, "the coverage is mirrored");
        assert_eq!(layer.channels()[0].data[2], 255);
        let source = resolve_path(&doc, "0").unwrap().mask.as_ref().unwrap();
        assert!(
            layer.channels()[0]
                .data
                .shares(source.data.as_ref().unwrap()),
            "the stroke start shares the mask's plane instead of copying it"
        );
        assert!(mask.document.composite.data.is_empty(), "no composite");
    }

    #[test]
    fn coverage_and_rgba_documents_paint_the_same_coverage() {
        use pictura_paint::spacing::SpacingMode;
        use pictura_paint::{Rgba, Stroke, StrokeConfig, StrokeSample};

        let doc = masked_doc();
        let cfg = StrokeConfig {
            color: Rgba {
                r: 255,
                g: 255,
                b: 255,
                a: 255,
            },
            diameter: 3,
            hardness: 100,
            opacity: 100,
            flow: 100,
            spacing: SpacingMode::Fixed(10),
            ..Default::default()
        };
        let samples = [
            StrokeSample {
                x: 1.0,
                y: 1.0,
                pressure: 1.0,
            },
            StrokeSample {
                x: 2.0,
                y: 3.0,
                pressure: 1.0,
            },
        ];
        let paint = |mut document: Document| {
            let mut stroke = Stroke::begin_at(&document, "0", cfg).expect("stroke begins");
            for sample in samples {
                stroke.sample(&mut document, sample);
            }
            stroke.finish();
            document
        };

        let pixels = coverage(&doc)
            .into_iter()
            .flat_map(|v| [v, v, v, 255])
            .collect::<Vec<_>>();
        let mut reference = Document::from_rgba("reference", doc.width, doc.height, &pixels);
        reference.layers[0].lock = LockFlags::default().with(LockFlags::TRANSPARENCY, true);
        let rgba = paint(reference);
        let coverage = paint(mask_document_coverage(&doc, "0").unwrap().document);

        let channel0 = |d: &Document| {
            d.layers[0]
                .channels()
                .iter()
                .find(|c| c.id == 0)
                .expect("coverage channel")
                .data
                .to_vec()
        };
        let (a, b) = (channel0(&rgba), channel0(&coverage));
        assert_eq!(a.len(), b.len(), "same plane size");
        for (i, (x, y)) in a.iter().zip(b.iter()).enumerate() {
            assert!(
                (*x as i32 - *y as i32).abs() <= 1,
                "pixel {i}: RGBA {x} vs 1-channel {y}"
            );
        }
    }

    #[test]
    fn refusals_leave_the_document_alone() {
        let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
        let copy = doc.clone();
        assert!(mask_document(&doc, "0").is_none(), "no mask");
        assert!(!write_mask_back(&mut doc, "0", &copy, None));
        assert!(mask_document(&doc, "9").is_none(), "no path");
        let masked = masked_doc();
        let empty = doc_with(vec![]);
        assert!(mask_document(&masked, "9").is_none());
        assert!(mask_document(&empty, "0").is_none());
    }

    #[test]
    fn a_malformed_zero_sized_mask_refuses() {
        let mut doc = masked_doc();
        doc.layers[0].mask.as_mut().unwrap().rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 0,
            right: 0,
        };
        let copy = doc.clone();
        assert!(mask_document(&doc, "0").is_none());
        assert!(!write_mask_back(&mut doc, "0", &copy, None));
    }

    fn mask_rect(left: i32, top: i32, w: i32, h: i32) -> PsdRect {
        PsdRect {
            top,
            left,
            bottom: top + h,
            right: left + w,
        }
    }

    fn masked_with(rect: PsdRect, data: Option<Vec<u8>>, default_color: u8) -> Document {
        let mut layer = pixel_layer("base", 8, 8, 40);
        layer.mask = Some(LayerMask {
            rect,
            default_color,
            data: data.map(Into::into),
            ..Default::default()
        });
        let mut doc = Document::new(
            rect.right.max(1) as u32,
            rect.bottom.max(1) as u32,
            ColorMode::Rgb,
            BitDepth::Eight,
        );
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        doc
    }

    fn move_mask_selection_content(
        doc: &mut Document,
        path: &str,
        coverage: &[u8],
        dx: i32,
        dy: i32,
        duplicate: bool,
        background: u8,
    ) -> bool {
        let canvas = doc.width as usize * doc.height as usize;
        if coverage.len() == canvas {
            let coverage = Plane::from(coverage.to_vec());
            return {
                let (width, height) = (doc.width, doc.height);
                match pictura_core::Coverage::for_canvas(&(coverage), width, height) {
                    Some(coverage) => super::move_mask_selection_content(
                        doc, path, &coverage, dx, dy, duplicate, background,
                    ),
                    None => false,
                }
            };
        }
        let Some(mask) = resolve_path(doc, path).and_then(|l| l.mask.as_ref()) else {
            return false;
        };
        let w = mask.rect.width().max(0) as usize;
        let h = mask.rect.height().max(0) as usize;
        if coverage.len() != w * h {
            let coverage = Plane::from(coverage.to_vec());
            return {
                let (width, height) = (doc.width, doc.height);
                match pictura_core::Coverage::for_canvas(&(coverage), width, height) {
                    Some(coverage) => super::move_mask_selection_content(
                        doc, path, &coverage, dx, dy, duplicate, background,
                    ),
                    None => false,
                }
            };
        }
        let mut expanded = vec![0; canvas];
        for y in 0..h {
            for x in 0..w {
                let (tx, ty) = (mask.rect.left + x as i32, mask.rect.top + y as i32);
                if tx >= 0 && ty >= 0 && tx < doc.width as i32 && ty < doc.height as i32 {
                    expanded[ty as usize * doc.width as usize + tx as usize] = coverage[y * w + x];
                }
            }
        }
        let expanded = Plane::from(expanded);
        {
            let (width, height) = (doc.width, doc.height);
            match pictura_core::Coverage::for_canvas(&(expanded), width, height) {
                Some(coverage) => super::move_mask_selection_content(
                    doc, path, &coverage, dx, dy, duplicate, background,
                ),
                None => false,
            }
        }
    }

    #[test]
    fn move_mask_selection_translates_and_fills_background() {
        let mut doc = masked_with(mask_rect(0, 0, 4, 1), Some(vec![0, 64, 128, 255]), 255);
        let channels = doc.layers[0].channels().clone();
        assert!(move_mask_selection_content(
            &mut doc, "0", &[255; 4], 1, 0, false, 255
        ));
        assert_eq!(coverage(&doc), vec![0, 0, 64, 128, 255]);
        assert_eq!(
            doc.layers[0].channels(),
            &channels,
            "layer pixels untouched"
        );
        assert!(doc.layers[0].mask.is_some());
    }

    #[test]
    fn move_mask_selection_blends_partial_coverage() {
        let mut doc = masked_with(mask_rect(0, 0, 4, 1), Some(vec![0, 255, 0, 0]), 0);
        assert!(move_mask_selection_content(
            &mut doc,
            "0",
            &[0, 128, 128, 0],
            1,
            0,
            false,
            255
        ));
        assert_eq!(coverage(&doc), vec![0, 127, 128, 0]);
    }

    #[test]
    fn move_mask_selection_retains_past_the_mask_rect() {
        let mut doc = masked_with(mask_rect(5, 7, 3, 1), Some(vec![10, 20, 30]), 0);
        let rect = doc.layers[0].mask.as_ref().unwrap().rect;
        assert!(move_mask_selection_content(
            &mut doc, "0", &[255; 3], 1, 0, false, 99
        ));
        let mask = doc.layers[0].mask.as_ref().unwrap();
        assert_eq!(
            (
                super::super::mask_domain::stored(mask, 5, 7),
                super::super::mask_domain::stored(mask, 6, 7),
                super::super::mask_domain::stored(mask, 7, 7),
                super::super::mask_domain::stored(mask, 8, 7)
            ),
            (0, 10, 20, 30)
        );
        assert_eq!(mask.rect, mask_rect(0, 0, rect.right + 1, rect.bottom));
    }

    #[test]
    fn move_mask_selection_duplicate_keeps_the_source() {
        let mut doc = masked_with(mask_rect(0, 0, 6, 1), Some(vec![10, 20, 30, 0, 0, 0]), 0);
        assert!(move_mask_selection_content(
            &mut doc, "0", &[255; 6], 3, 0, true, 99
        ));
        assert_eq!(coverage(&doc), vec![10, 20, 30, 10, 20, 30, 0, 0, 0]);
    }

    #[test]
    fn move_mask_selection_leaves_pixels_and_mask_metadata_unchanged() {
        let mut doc = masked_with(mask_rect(2, 3, 4, 2), Some(vec![0; 8]), 0);
        let channels = doc.layers[0].channels().clone();
        let rect = doc.layers[0].mask.as_ref().unwrap().rect;
        assert!(move_mask_selection_content(
            &mut doc, "0", &[255; 8], 1, 0, false, 0
        ));
        assert_eq!(doc.layers[0].channels(), &channels);
        let mask = doc.layers[0].mask.as_ref().unwrap();
        assert_eq!(mask.rect, mask_rect(0, 0, rect.right + 1, rect.bottom));
        assert_eq!(mask.default_color, 0);
    }

    #[test]
    fn move_mask_selection_materializes_missing_data() {
        let mut doc = masked_with(mask_rect(0, 0, 2, 1), None, 200);
        assert!(move_mask_selection_content(
            &mut doc, "0", &[255; 2], 1, 0, false, 0
        ));
        assert_eq!(coverage(&doc), vec![0, 255, 255]);

        let mut doc = masked_with(mask_rect(0, 0, 2, 1), Some(vec![7, 7, 7]), 200);
        let original = doc.clone();
        assert!(!move_mask_selection_content(
            &mut doc, "0", &[255; 2], 1, 0, false, 0
        ));
        assert_eq!(doc, original);
    }

    #[test]
    fn move_mask_selection_refuses_a_mismatched_selection_plane() {
        let mut doc = masked_with(mask_rect(0, 0, 2, 1), Some(vec![0, 0]), 0);
        let before = doc.clone();
        assert!(!move_mask_selection_content(
            &mut doc, "0", &[255; 3], 1, 0, false, 0
        ));
        assert_eq!(doc, before);

        let mut no_mask = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
        assert!(!move_mask_selection_content(
            &mut no_mask,
            "0",
            &[255; 4],
            1,
            0,
            false,
            0
        ));
    }

    #[test]
    fn move_mask_selection_refuses_an_empty_coverage() {
        let mut doc = masked_with(mask_rect(0, 0, 2, 1), Some(vec![0, 0]), 0);
        let before = doc.clone();
        assert!(!move_mask_selection_content(
            &mut doc,
            "0",
            &[0, 0],
            1,
            0,
            false,
            255
        ));
        assert_eq!(doc, before);
    }

    #[test]
    fn move_mask_selection_ignores_layer_locks() {
        let mut doc = masked_with(mask_rect(0, 0, 2, 1), Some(vec![0, 255]), 0);
        doc.layers[0].lock = LockFlags::default()
            .with(LockFlags::POSITION, true)
            .with(LockFlags::PIXELS, true);
        assert!(move_mask_selection_content(
            &mut doc, "0", &[255; 2], 1, 0, false, 99
        ));
        assert_eq!(coverage(&doc), vec![0, 0, 255]);
    }

    #[test]
    fn move_mask_selection_works_on_a_group_mask() {
        let mut group = pixel_layer("group", 4, 1, 0);
        group.set_group_children(pictura_core::LayerStack::default());
        group.channels_mut().clear();
        group.mask = Some(LayerMask {
            rect: mask_rect(0, 0, 4, 1),
            default_color: 0,
            data: Some(vec![0, 255, 0, 255].into()),
            ..Default::default()
        });
        let mut doc = doc_with(vec![group]);
        assert!(move_mask_selection_content(
            &mut doc, "0", &[255; 4], 1, 0, false, 0
        ));
        let mask = doc.layers[0].mask.as_ref().unwrap();
        assert_eq!(
            (0..5)
                .map(|x| super::super::mask_domain::stored(mask, x, 0))
                .collect::<Vec<_>>(),
            vec![0, 0, 255, 0, 255]
        );
        assert_eq!(mask.rect, mask_rect(0, 0, 5, 4));
    }

    /// The pre-bounding full-plane loop, kept as the oracle for the bounded move.
    fn reference_move(
        mask: &[u8],
        coverage: &[u8],
        w: usize,
        h: usize,
        dx: i32,
        dy: i32,
        duplicate: bool,
    ) -> Vec<u8> {
        let background = 0;
        let snapshot = mask.to_vec();
        let mut out = snapshot.clone();
        if !duplicate {
            for (i, &selected) in coverage.iter().enumerate() {
                if selected != 0 {
                    out[i] = blend(background, selected, snapshot[i]);
                }
            }
        }
        for dest_y in 0..h {
            for dest_x in 0..w {
                let src_x = dest_x as i32 - dx;
                let src_y = dest_y as i32 - dy;
                if src_x < 0 || src_y < 0 || src_x >= w as i32 || src_y >= h as i32 {
                    continue;
                }
                let src = src_y as usize * w + src_x as usize;
                let selected = coverage[src];
                if selected == 0 {
                    continue;
                }
                let dest = dest_y * w + dest_x;
                out[dest] = blend(snapshot[src], selected, out[dest]);
            }
        }
        out
    }

    fn plane_doc(w: u32, h: u32, mask: &[u8]) -> Document {
        let mut layer = pixel_layer("base", w, h, 40);
        layer.mask = Some(LayerMask {
            rect: mask_rect(0, 0, w as i32, h as i32),
            default_color: 255,
            data: Some(mask.to_vec().into()),
            ..Default::default()
        });
        let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        doc
    }

    /// Fixed-seed LCG so the equivalence case is deterministic.
    fn next_byte(state: &mut u64) -> u8 {
        *state = state
            .wrapping_mul(6_364_136_223_846_793_005)
            .wrapping_add(1_442_695_040_888_963_407);
        (*state >> 33) as u8
    }

    fn moved_mask(
        mask: &[u8],
        coverage: &[u8],
        w: u32,
        h: u32,
        dx: i32,
        dy: i32,
        duplicate: bool,
    ) -> Vec<u8> {
        let mut doc = plane_doc(w, h, mask);
        assert!(move_mask_selection_content(
            &mut doc, "0", coverage, dx, dy, duplicate, 7
        ));
        mask_document_coverage(&doc, "0").unwrap().document.layers[0].channels()[0]
            .data
            .to_vec()
    }

    #[test]
    fn bounded_mask_move_equals_the_full_plane_move() {
        let (w, h) = (64usize, 64usize);
        let mut state = 0x5eed_1234_u64;
        let mask: Vec<u8> = (0..w * h).map(|_| next_byte(&mut state)).collect();
        // A quarter-covered plane with soft edges, so partial coverage and the
        // empty border are both exercised.
        let coverage: Vec<u8> = (0..w * h)
            .map(|i| {
                let (x, y) = (i % w, i / w);
                if (12..52).contains(&x) && (10..40).contains(&y) {
                    next_byte(&mut state)
                } else {
                    0
                }
            })
            .collect();
        for (dx, dy) in [(5, -3), (-9, 11), (0, 7), (-70, 3), (70, -70)] {
            for duplicate in [false, true] {
                let expected = reference_move(&mask, &coverage, w, h, dx, dy, duplicate);
                let actual = moved_mask(&mask, &coverage, w as u32, h as u32, dx, dy, duplicate);
                assert_eq!(
                    actual, expected,
                    "bounded move differs from the full-plane loop at ({dx}, {dy}), duplicate={duplicate}"
                );
            }
        }
    }

    #[test]
    fn bounded_mask_move_leaves_outside_pixels_untouched() {
        let (w, h) = (32usize, 32usize);
        let mask: Vec<u8> = (0..w * h).map(|i| (i * 7 % 251) as u8).collect();
        let mut coverage = vec![0u8; w * h];
        for y in 8..24 {
            for x in 8..24 {
                coverage[y * w + x] = 255;
            }
        }
        let (dx, dy) = (4, 4);
        let actual = moved_mask(&mask, &coverage, w as u32, h as u32, dx, dy, false);
        let source = (8, 8, 24, 24);
        let destination = (12, 12, 28, 28);
        for y in 0..h {
            for x in 0..w {
                let inside = ((source.0..source.2).contains(&x)
                    && (source.1..source.3).contains(&y))
                    || ((destination.0..destination.2).contains(&x)
                        && (destination.1..destination.3).contains(&y));
                if !inside {
                    assert_eq!(
                        actual[y * w + x],
                        mask[y * w + x],
                        "pixel ({x}, {y}) outside the move changed"
                    );
                }
            }
        }
    }
}
