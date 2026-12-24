use std::sync::atomic::{AtomicBool, AtomicU32, Ordering};

use pictura_core::{BitDepth, Channel, ColorMode, Document, Layer, LayerStack, PsdRect};

use super::{check, Error, Map, Plan};
use crate::{CompositeScope, DocumentComposite};

const SEAM_CELLS: usize = 1_000_000;
const IDS: [i16; 4] = [0, 1, 2, -1];

pub fn source_layer(name: &str, width: u32, height: u32, rgba: &[u8]) -> Layer {
    let mut layer = super::super::super::create::empty_pixel_layer(name);
    layer.rect.right = width as i32;
    layer.rect.bottom = height as i32;
    let pixels = rgba.as_chunks::<4>().0;
    let planes = std::array::from_fn(|c| pixels.iter().map(|pixel| pixel[c]).collect());
    write_planes(&mut layer, planes);
    layer
}

fn write_planes(layer: &mut Layer, planes: [Vec<u8>; 4]) {
    layer.set_channels(
        IDS.into_iter()
            .zip(planes)
            .map(|(id, data)| Channel {
                id,
                data: data.into(),
            })
            .collect(),
    );
}

pub(super) fn output_document(width: u32, height: u32, layers: Vec<Layer>) -> Document {
    let mut doc = Document::new(width, height, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(layers);
    doc
}

pub(super) fn render(
    layers: &[Layer],
    plan: &Plan,
    blend: bool,
    cancel: &AtomicBool,
    progress: &AtomicU32,
) -> Result<Document, Error> {
    if layers.len() != plan.maps.len() {
        return Err(Error::Projection);
    }
    let mut output = Vec::with_capacity(layers.len());
    for (index, ((layer, map), bounds)) in layers
        .iter()
        .zip(&plan.maps)
        .zip(&plan.bounds.layers)
        .enumerate()
    {
        check(cancel)?;
        let mut warped = warp(layer, map, *bounds, cancel)?;
        let (dx, dy) = (plan.bounds.union.left, plan.bounds.union.top);
        warped.rect = PsdRect {
            left: bounds.left - dx,
            top: bounds.top - dy,
            right: bounds.right - dx,
            bottom: bounds.bottom - dy,
        };
        output.push(warped);
        progress.store(
            550 + (300 * (index + 1) / layers.len()) as u32,
            Ordering::Relaxed,
        );
    }

    let mut document = output_document(plan.bounds.width, plan.bounds.height, output);
    if blend {
        apply_masks(&mut document, cancel)?;
    }
    check(cancel)?;
    DocumentComposite::new(&mut document).refresh(CompositeScope::Full, false);
    check(cancel)?;
    progress.store(970, Ordering::Relaxed);
    Ok(document)
}

fn warp(layer: &Layer, map: &Map, bounds: PsdRect, cancel: &AtomicBool) -> Result<Layer, Error> {
    let w = layer.rect.width() as usize;
    let h = layer.rect.height() as usize;
    let channels = layer.channels();
    let source = IDS.map(|id| {
        channels
            .iter()
            .find(|c| c.id == id && c.data.len() == w * h)
            .map(|c| c.data.as_slice())
    });
    let [Some(r), Some(g), Some(b), Some(a)] = source else {
        return Err(Error::Projection);
    };
    let source = [r, g, b, a];
    let pixels = bounds.width() as usize * bounds.height() as usize;
    let mut planes: [Vec<u8>; 4] = std::array::from_fn(|_| Vec::with_capacity(pixels));
    for y in bounds.top..bounds.bottom {
        check(cancel)?;
        for x in bounds.left..bounds.right {
            let rgba = map
                .inverse(f64::from(x) + 0.5, f64::from(y) + 0.5)
                .and_then(|(x, y)| sample_rgba(source, w, h, x, y))
                .unwrap_or_default();
            for (p, value) in planes.iter_mut().zip(rgba) {
                p.push(value);
            }
        }
    }
    let mut output = super::super::super::create::empty_pixel_layer(&layer.name);
    output.rect = bounds;
    write_planes(&mut output, planes);
    Ok(output)
}

fn sample_rgba(planes: [&[u8]; 4], w: usize, h: usize, x: f64, y: f64) -> Option<[u8; 4]> {
    if !x.is_finite() || !y.is_finite() || x < 0.0 || y < 0.0 || x >= w as f64 || y >= h as f64 {
        return None;
    }
    let x = (x - 0.5).clamp(0.0, (w - 1) as f64);
    let y = (y - 0.5).clamp(0.0, (h - 1) as f64);
    let (left, top) = (x.floor() as usize, y.floor() as usize);
    let (right, bottom) = ((left + 1).min(w - 1), (top + 1).min(h - 1));
    let (dx, dy) = (x.fract(), y.fract());
    let samples = [
        (top * w + left, (1.0 - dx) * (1.0 - dy)),
        (top * w + right, dx * (1.0 - dy)),
        (bottom * w + left, (1.0 - dx) * dy),
        (bottom * w + right, dx * dy),
    ];
    let mut premul = [0.0; 4];
    for (loc, weight) in samples {
        let alpha = weight * f64::from(planes[3][loc]);
        for channel in 0..3 {
            premul[channel] += f64::from(planes[channel][loc]) * alpha;
        }
        premul[3] += alpha;
    }
    if premul[3] == 0.0 {
        return Some([0; 4]);
    }
    Some(std::array::from_fn(|c| {
        let value = if c == 3 {
            premul[3]
        } else {
            premul[c] / premul[3]
        };
        value.round() as u8
    }))
}

pub(super) fn seam_grid_cells(width: u32, height: u32) -> u64 {
    let (w, h) = (width as usize, height as usize);
    let step = seam_step(w, h);
    (w.div_ceil(step) * h.div_ceil(step)) as u64
}

fn seam_step(width: usize, height: usize) -> usize {
    (1..=height.max(width))
        .find(|&step| width.div_ceil(step) * height.div_ceil(step) <= SEAM_CELLS)
        .unwrap_or(1)
}

pub(super) fn apply_masks(doc: &mut Document, cancel: &AtomicBool) -> Result<u64, Error> {
    let step = seam_step(doc.width as usize, doc.height as usize);
    let (masks, count) =
        super::super::super::auto_blend::photomerge_panorama_masks(doc, step, cancel)
            .map_err(|_| Error::Cancelled)?;
    for (layer, mask) in doc.layers.iter_mut().zip(masks) {
        layer.mask = Some(mask);
    }
    ensure_coverage(doc, cancel)?;
    Ok(count)
}

#[derive(Clone, Copy, Default)]
struct Coverage {
    top: usize,
    count: u8,
    visible: bool,
}

fn ensure_coverage(doc: &mut Document, cancel: &AtomicBool) -> Result<(), Error> {
    let mut coverage = vec![Coverage::default(); doc.width as usize];
    for y in 0..doc.height as i32 {
        check(cancel)?;
        coverage.fill(Coverage::default());
        for (index, layer) in doc.layers.iter().enumerate() {
            if y < layer.rect.top || y >= layer.rect.bottom {
                continue;
            }
            let left = layer.rect.left as usize;
            let right = layer.rect.right as usize;
            let width = right - left;
            let row = (y - layer.rect.top) as usize * width;
            let Some(alpha) = layer.channels().iter().find(|c| c.id == -1) else {
                continue;
            };
            let Some(mask) = layer.mask.as_ref().and_then(|mask| mask.data.as_ref()) else {
                continue;
            };
            for (x, pixel) in coverage[left..right].iter_mut().enumerate() {
                let a = alpha.data[row + x];
                if a != 0 {
                    pixel.count += 1;
                    pixel.top = index;
                    pixel.visible |= u16::from(a) * u16::from(mask[row + x]) >= 128;
                }
            }
        }
        for (index, layer) in doc.layers.iter_mut().enumerate() {
            if y < layer.rect.top || y >= layer.rect.bottom {
                continue;
            }
            let left = layer.rect.left as usize;
            let right = layer.rect.right as usize;
            let row = (y - layer.rect.top) as usize * (right - left);
            let Some(mask) = layer.mask.as_mut().and_then(|mask| mask.data.as_mut()) else {
                continue;
            };
            for (x, pixel) in coverage[left..right].iter().enumerate() {
                if pixel.top == index
                    && (pixel.count == 1 || (pixel.count > 1 && !pixel.visible))
                    && mask[row + x] != 255
                {
                    mask[row + x] = 255;
                }
            }
        }
    }
    Ok(())
}
