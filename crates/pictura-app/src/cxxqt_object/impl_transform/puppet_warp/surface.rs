//! Source buffers, mesh rasterization, and write-back for Puppet Warp.

use pictura_core::{
    BitDepth, Channel, ColorMode, Layer, LayerMask, PixelBuffer, Plane, PsdRect, Samples,
    SourceChannels, VectorMask, VectorSubpath,
};
use pictura_ops::puppet_warp::{DepthSample, Mesh, MAX_PIXELS};

/// A mesh source: one sample type with the channel ids its planes represent.
pub(super) enum Pixels {
    Eight {
        buffer: PixelBuffer<u8>,
        ids: Vec<i16>,
    },
    Sixteen {
        buffer: PixelBuffer<u16>,
        ids: Vec<i16>,
    },
    ThirtyTwo {
        buffer: PixelBuffer<f32>,
        ids: Vec<i16>,
    },
}

pub(super) fn dimensions(rect: PsdRect) -> Option<(u32, u32)> {
    let w = u32::try_from(rect.right.checked_sub(rect.left)?).ok()?;
    let h = u32::try_from(rect.bottom.checked_sub(rect.top)?).ok()?;
    (w > 0 && h > 0 && u64::from(w) * u64::from(h) <= MAX_PIXELS).then_some((w, h))
}

impl Pixels {
    pub(super) fn width(&self) -> u32 {
        match self {
            Pixels::Eight { buffer, .. } => buffer.width,
            Pixels::Sixteen { buffer, .. } => buffer.width,
            Pixels::ThirtyTwo { buffer, .. } => buffer.width,
        }
    }

    pub(super) fn height(&self) -> u32 {
        match self {
            Pixels::Eight { buffer, .. } => buffer.height,
            Pixels::Sixteen { buffer, .. } => buffer.height,
            Pixels::ThirtyTwo { buffer, .. } => buffer.height,
        }
    }

    pub(super) fn depth(&self) -> BitDepth {
        match self {
            Pixels::Eight { .. } => BitDepth::Eight,
            Pixels::Sixteen { .. } => BitDepth::Sixteen,
            Pixels::ThirtyTwo { .. } => BitDepth::ThirtyTwo,
        }
    }

    pub(super) fn raster(
        &self,
        mesh: &Mesh,
        default: Option<f64>,
        origin: [f64; 2],
        scale: f64,
        width: u32,
        height: u32,
    ) -> Option<Pixels> {
        match self {
            Pixels::Eight { buffer, ids } => {
                let default = default.map(u8::from_mesh);
                mesh.raster(buffer, default, origin, scale, width, height)
                    .map(|buffer| Pixels::Eight {
                        buffer,
                        ids: ids.clone(),
                    })
            }
            Pixels::Sixteen { buffer, ids } => {
                let default = default.map(u16::from_mesh);
                mesh.raster(buffer, default, origin, scale, width, height)
                    .map(|buffer| Pixels::Sixteen {
                        buffer,
                        ids: ids.clone(),
                    })
            }
            Pixels::ThirtyTwo { buffer, ids } => {
                let default = default.map(f32::from_mesh);
                mesh.raster(buffer, default, origin, scale, width, height)
                    .map(|buffer| Pixels::ThirtyTwo {
                        buffer,
                        ids: ids.clone(),
                    })
            }
        }
    }
}

fn color_ids(colors: usize) -> Vec<i16> {
    (0..colors as i16).chain([-1]).collect()
}

/// Pad a planar buffer into `rect`, filling the new area with `fill`.
pub(super) fn pad_buffer<T: pictura_core::TileSample>(
    source: &PixelBuffer<T>,
    source_rect: PsdRect,
    rect: PsdRect,
    fill: T,
) -> Option<PixelBuffer<T>> {
    let (width, height) = dimensions(rect)?;
    let x = usize::try_from(source_rect.left.checked_sub(rect.left)?).ok()?;
    let y = usize::try_from(source_rect.top.checked_sub(rect.top)?).ok()?;
    let source_width = source.width as usize;
    let source_height = source.height as usize;
    if x.checked_add(source_width)? > width as usize
        || y.checked_add(source_height)? > height as usize
    {
        return None;
    }
    let mut padded = PixelBuffer::new(width, height, source.channels);
    padded.data.fill(fill);
    let source_plane = source.pixel_count();
    let dest_plane = width as usize * height as usize;
    for channel in 0..source.channels as usize {
        for row in 0..source_height {
            let from = channel * source_plane + row * source_width;
            let to = channel * dest_plane + (y + row) * width as usize + x;
            padded.data[to..to + source_width]
                .copy_from_slice(&source.data[from..from + source_width]);
        }
    }
    Some(padded)
}

pub(super) fn pad_gray(
    source: &PixelBuffer<u8>,
    source_rect: PsdRect,
    rect: PsdRect,
    fill: u8,
) -> Option<PixelBuffer<u8>> {
    pad_buffer(source, source_rect, rect, fill)
}

fn plane_u16(store: &SourceChannels, id: i16) -> Option<&Plane<u16>> {
    match &store.planes.iter().find(|(plane, _)| *plane == id)?.1 {
        Samples::U16(plane) => Some(plane),
        _ => None,
    }
}

fn plane_f32(store: &SourceChannels, id: i16) -> Option<&Plane<f32>> {
    match &store.planes.iter().find(|(plane, _)| *plane == id)?.1 {
        Samples::F32(plane) => Some(plane),
        _ => None,
    }
}

fn read_u16(
    store: &SourceChannels,
    id: i16,
    out: &mut [u16],
    width: usize,
    height: usize,
) -> Option<()> {
    plane_u16(store, id)?.read_rect_into(0..width, 0..height, width, out);
    Some(())
}

fn read_f32(
    store: &SourceChannels,
    id: i16,
    out: &mut [f32],
    width: usize,
    height: usize,
) -> Option<()> {
    plane_f32(store, id)?.read_rect_into(0..width, 0..height, width, out);
    Some(())
}

/// A retained native color store as RGBA/gray-alpha samples at `rect`, or
/// `None` when the store is missing, stale, or of another depth.
pub(super) fn native_source(
    mode: ColorMode,
    depth: BitDepth,
    layer: &Layer,
    rect: PsdRect,
) -> Option<Pixels> {
    let store = layer.source_channels.as_ref()?;
    if store.depth != depth || store.rect != layer.rect {
        return None;
    }
    let colors = if mode == ColorMode::Rgb { 3 } else { 1 };
    let channels = (colors + 1) as u8;
    let ids = color_ids(colors);
    let (width, height) = dimensions(layer.rect)?;
    let (w, h) = (width as usize, height as usize);
    let plane = w.checked_mul(h)?;
    match depth {
        BitDepth::Sixteen => {
            let mut buffer = PixelBuffer::<u16>::new(width, height, channels);
            let data = buffer.data.as_mut_slice();
            data[colors * plane..].fill(u16::from_mesh(1.0));
            for id in 0..colors {
                read_u16(
                    store,
                    id as i16,
                    &mut data[id * plane..(id + 1) * plane],
                    w,
                    h,
                )?;
            }
            if let Some(alpha) = plane_u16(store, -1) {
                alpha.read_rect_into(
                    0..w,
                    0..h,
                    w,
                    &mut data[colors * plane..(colors + 1) * plane],
                );
            }
            pad_buffer(&buffer, layer.rect, rect, 0).map(|buffer| Pixels::Sixteen { buffer, ids })
        }
        BitDepth::ThirtyTwo => {
            let mut buffer = PixelBuffer::<f32>::new(width, height, channels);
            let data = buffer.data.as_mut_slice();
            data[colors * plane..].fill(f32::from_mesh(1.0));
            for id in 0..colors {
                read_f32(
                    store,
                    id as i16,
                    &mut data[id * plane..(id + 1) * plane],
                    w,
                    h,
                )?;
            }
            if let Some(alpha) = plane_f32(store, -1) {
                alpha.read_rect_into(
                    0..w,
                    0..h,
                    w,
                    &mut data[colors * plane..(colors + 1) * plane],
                );
            }
            pad_buffer(&buffer, layer.rect, rect, 0.0)
                .map(|buffer| Pixels::ThirtyTwo { buffer, ids })
        }
        _ => None,
    }
}

/// An 8-bit color layer as gray-alpha or RGBA, padded into `rect`.
pub(super) fn eight_source(layer: &Layer, rect: PsdRect) -> Option<Pixels> {
    let buffer = super::super::super::helpers_composite::layer_buffer(layer)?;
    let ids = color_ids(buffer.channels as usize - 1);
    let buffer = pad_buffer(&buffer, layer.rect, rect, 0)?;
    Some(Pixels::Eight { buffer, ids })
}

pub(super) fn mask_source(mask: &LayerMask, rect: PsdRect) -> Option<Pixels> {
    let (width, height) = dimensions(mask.rect)?;
    let source = PixelBuffer {
        width,
        height,
        channels: 1,
        data: mask.data.clone()?,
    };
    let buffer = pad_buffer(&source, mask.rect, rect, mask.default_color)?;
    Some(Pixels::Eight {
        buffer,
        ids: vec![-2],
    })
}

pub(super) fn linked_mask_source(mask: &LayerMask, rect: PsdRect) -> Option<PixelBuffer<u8>> {
    let (width, height) = dimensions(mask.rect)?;
    let source = PixelBuffer {
        width,
        height,
        channels: 1,
        data: mask.data.clone()?,
    };
    pad_gray(&source, mask.rect, rect, mask.default_color)
}

fn samples_for(pixels: &Pixels) -> Vec<(i16, Samples)> {
    match pixels {
        Pixels::Eight { buffer, ids } => ids
            .iter()
            .enumerate()
            .map(|(index, id)| {
                (
                    *id,
                    Samples::U8(plane_slice(&buffer.data, index, buffer.pixel_count()).into()),
                )
            })
            .collect(),
        Pixels::Sixteen { buffer, ids } => ids
            .iter()
            .enumerate()
            .map(|(index, id)| {
                (
                    *id,
                    Samples::U16(plane_slice(&buffer.data, index, buffer.pixel_count()).into()),
                )
            })
            .collect(),
        Pixels::ThirtyTwo { buffer, ids } => ids
            .iter()
            .enumerate()
            .map(|(index, id)| {
                (
                    *id,
                    Samples::F32(plane_slice(&buffer.data, index, buffer.pixel_count()).into()),
                )
            })
            .collect(),
    }
}

fn plane_slice<T: pictura_core::TileSample>(
    plane: &Plane<T>,
    index: usize,
    count: usize,
) -> Vec<T> {
    let data = plane.as_slice();
    data[index * count..(index + 1) * count].to_vec()
}

/// Write warped color samples back. An 8-bit result retires a retained store,
/// as the existing 8-bit path does; a native result replaces it and narrows the
/// 8-bit channels so the writer re-emits the native planes.
pub(super) fn replace_color(
    layer: &mut Layer,
    rect: PsdRect,
    pixels: &Pixels,
    linked_mask: Option<&PixelBuffer<u8>>,
    linked_default: Option<u8>,
) {
    let depth = pixels.depth();
    let planes = samples_for(pixels);
    pictura_codec::edit_layer(layer, |parts| {
        let old_mask = parts
            .source_channels
            .as_ref()
            .and_then(|store| store.planes.iter().find(|(id, _)| *id == -2).cloned());
        parts.rect = rect;
        parts.channels = planes
            .iter()
            .map(|(id, samples)| Channel {
                id: *id,
                data: samples.narrow_to_u8().into(),
            })
            .collect();
        parts.raw_channels.retain(|channel| channel.id == -2);
        if depth == BitDepth::Eight {
            parts.source_channels = None;
        } else {
            let mut next = planes;
            if linked_mask.is_none() {
                if let Some(mask) = old_mask {
                    next.push(mask);
                }
            }
            parts.source_channels = Some(SourceChannels::new(depth, rect, next));
        }
        if let Some(mask) = linked_mask {
            if let Some(existing) = &mut parts.mask {
                existing.rect = rect;
                existing.data = Some(mask.data.clone());
            }
            parts.raw_channels.retain(|channel| channel.id != -2);
            parts.channels.retain(|channel| channel.id != -2);
            if let Some(store) = &mut parts.source_channels {
                store.planes.retain(|(id, _)| *id != -2);
            }
        }
        if let Some(default) = linked_default {
            if let Some(mask) = &mut parts.mask {
                mask.default_color = default;
            }
        }
    });
}

/// Write a warped raster mask back, dropping a stale native `-2` plane.
pub(super) fn replace_mask(layer: &mut Layer, rect: PsdRect, pixels: &Pixels) {
    let Pixels::Eight { buffer, .. } = pixels else {
        return;
    };
    let data = plane_slice(&buffer.data, 0, buffer.pixel_count());
    pictura_codec::edit_layer(layer, |parts| {
        if let Some(mask) = &mut parts.mask {
            mask.rect = rect;
            mask.data = Some(data.clone().into());
        }
        parts.raw_channels.retain(|channel| channel.id != -2);
        parts.channels.retain(|channel| channel.id != -2);
        if let Some(store) = &mut parts.source_channels {
            store.planes.retain(|(id, _)| *id != -2);
        }
    });
}

pub(super) fn replace_vector(
    layer: &mut Layer,
    subpaths: Vec<VectorSubpath>,
    width: u32,
    height: u32,
) -> bool {
    let Some(old) = layer.vector_mask.as_ref() else {
        return false;
    };
    layer.vector_mask = Some(VectorMask {
        explicit_empty: old.explicit_empty && subpaths.is_empty(),
        subpaths,
        invert: old.invert,
        disabled: old.disabled,
        density: old.density,
        feather_bits: old.feather_bits,
        rows: Default::default(),
    });
    pictura_render::sync_vector_mask_block(layer, width, height);
    true
}
