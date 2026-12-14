//! Native-depth JPEG 2000 decoding and document construction.
use super::boxes::{self, Header, Map};
use crate::probe::ImageBudget;
use jpeg2k::{DecodeLimits, DecodeParameters, Image};
use pictura_core::{
    BitDepth, ColorMode, Document, PixelBuffer, PsdRect, Samples, SourceChannels, SourcePlanes,
};

pub(crate) struct NativeImage {
    pub width: u32,
    pub height: u32,
    pub depth: BitDepth,
    pub colours: Vec<Vec<u16>>,
    pub alpha: Option<Vec<u16>>,
    pub icc: Option<Vec<u8>>,
    pub palette: Option<[u8; 768]>,
    pub indices: Option<Vec<u8>>,
    pub retain_indexed: bool,
}

fn sample(comp: &jpeg2k::CoreImageComp, x: u32, y: u32, x0: u32, y0: u32) -> Option<u16> {
    if comp.dx == 0
        || comp.dy == 0
        || comp.w == 0
        || comp.h == 0
        || comp.sgnd != 0
        || comp.prec == 0
        || comp.prec > 16
    {
        return None;
    }
    let cx = (x0.checked_add(x)? / comp.dx)
        .saturating_sub(comp.x0)
        .min(comp.w - 1);
    let cy = (y0.checked_add(y)? / comp.dy)
        .saturating_sub(comp.y0)
        .min(comp.h - 1);
    let at = (cy as usize)
        .checked_mul(comp.w as usize)?
        .checked_add(cx as usize)?;
    let value = *comp.data.get(at)?;
    if value < 0 || value as u32 >= (1u32 << comp.prec) {
        return None;
    }
    Some(value as u16)
}

fn promote(value: u16, from: u8, to: BitDepth) -> u16 {
    if from == 8 && to == BitDepth::Sixteen {
        value * 257
    } else {
        value
    }
}

pub(super) fn decode(bytes: &[u8], budget: ImageBudget) -> Option<NativeImage> {
    if budget.max_dimension == 0 || budget.max_alloc_bytes == 0 || budget.max_document_bytes == 0 {
        return None;
    }
    let raw = bytes.starts_with(&[0xff, 0x4f]);
    let header = if raw {
        None
    } else {
        Some(boxes::header(bytes)?)
    };
    let stream = header.as_ref().map_or(bytes, |h| h.codestream);
    if !stream.starts_with(&[0xff, 0x4f, 0xff, 0x51]) {
        return None;
    }
    let read = |at: usize| Some(u32::from_be_bytes(stream.get(at..at + 4)?.try_into().ok()?));
    let (x1, y1, x0, y0) = (read(8)?, read(12)?, read(16)?, read(20)?);
    let (width, height) = (x1.checked_sub(x0)?, y1.checked_sub(y0)?);
    if x0 != 0 || y0 != 0 {
        return None;
    }
    if header
        .as_ref()
        .is_some_and(|h| h.width != width || h.height != height)
    {
        return None;
    }
    let pixels = (width as usize).checked_mul(height as usize)?;
    let rgba = (pixels as u64).checked_mul(4)?;
    if width == 0
        || height == 0
        || width > budget.max_dimension
        || height > budget.max_dimension
        || rgba > budget.max_alloc_bytes
    {
        return None;
    }
    let indexed = header.as_ref().is_some_and(|h| h.palette.is_some());
    let retained = if indexed { bytes.len() as u64 } else { 0 };
    let estimate = (pixels as u64).checked_mul(40)?.checked_add(retained)?;
    if estimate > budget.max_document_bytes {
        return None;
    }
    let limits = DecodeLimits::new()
        .max_image_size(budget.max_dimension, budget.max_dimension)
        .max_tile_pixels(budget.max_alloc_bytes / 4)
        .max_mem_alloc(budget.max_alloc_bytes.saturating_mul(4))
        .max_metadata_len(1024 * 1024);
    let params = DecodeParameters::new()
        .strict(true)
        .limits(limits)
        .ignore_pclr_cmap_cdef();
    let image = Image::from_bytes_with(bytes, params).ok()?;
    if image.orig_width() != width || image.orig_height() != height {
        return None;
    }
    let comps = image.components();
    if let Some(h) = &header {
        if comps.len() != h.component_bits.len()
            || comps.iter().zip(&h.component_bits).any(|(comp, &bits)| {
                comp.sgnd != u32::from(bits >> 7) || comp.prec != u32::from((bits & 0x7f) + 1)
            })
        {
            return None;
        }
    }
    let (colour_count, maps, alpha) = if let Some(h) = &header {
        let maps = if h.palette.is_some() {
            h.maps.clone()
        } else {
            (0..comps.len())
                .map(|component| Map {
                    component,
                    palette_column: None,
                })
                .collect()
        };
        let maps = h
            .order
            .iter()
            .map(|&i| maps.get(i).copied())
            .collect::<Option<Vec<_>>>()?;
        (h.colours, maps, h.alpha)
    } else {
        let count = match comps.len() {
            1 => 1,
            3 => 3,
            _ => return None,
        };
        (
            count,
            (0..count)
                .map(|component| Map {
                    component,
                    palette_column: None,
                })
                .collect(),
            None,
        )
    };
    if maps.len() != colour_count + usize::from(alpha.is_some()) {
        return None;
    }
    let mut bits = Vec::with_capacity(maps.len());
    for map in &maps {
        let comp = comps.get(map.component)?;
        if comp.dx != 1
            || comp.dy != 1
            || comp.x0 != 0
            || comp.y0 != 0
            || comp.w != width
            || comp.h != height
            || comp.data.len() != (comp.w as usize).checked_mul(comp.h as usize)?
        {
            return None;
        }
        let precision = if let Some(column) = map.palette_column {
            let palette = header.as_ref()?.palette.as_ref()?;
            if comp.prec == 0 || comp.prec > 16 {
                return None;
            }
            *palette.bits.get(column)?
        } else {
            if !matches!(comp.prec, 8 | 16) {
                return None;
            }
            comp.prec as u8
        };
        bits.push(precision);
    }
    let depth = if bits.contains(&16) {
        BitDepth::Sixteen
    } else {
        BitDepth::Eight
    };
    let mut planes: Vec<Vec<u16>> = (0..maps.len())
        .map(|_| Vec::with_capacity(pixels))
        .collect();
    for y in 0..height {
        for x in 0..width {
            for (slot, map) in maps.iter().enumerate() {
                let value = sample(comps.get(map.component)?, x, y, x0, y0)?;
                let value = if let Some(column) = map.palette_column {
                    let palette = header.as_ref()?.palette.as_ref()?;
                    if usize::from(value) >= palette.rows {
                        return None;
                    }
                    *palette.values.get(
                        usize::from(value)
                            .checked_mul(palette.bits.len())?
                            .checked_add(column)?,
                    )?
                } else {
                    value
                };
                planes[slot].push(promote(value, bits[slot], depth));
            }
        }
    }
    let alpha = if alpha.is_some() {
        Some(planes.pop()?)
    } else {
        None
    };
    let (palette, indices) = if depth == BitDepth::Eight {
        indexed_representation(header.as_ref(), comps, width, height, x0, y0)?
    } else {
        (None, None)
    };
    Some(NativeImage {
        width,
        height,
        depth,
        colours: planes,
        alpha,
        icc: header.as_ref().and_then(|h| h.icc.clone()),
        palette,
        indices,
        retain_indexed: indexed && header.as_ref().is_some_and(|h| h.retainable),
    })
}

type IndexedRepresentation = (Option<[u8; 768]>, Option<Vec<u8>>);

fn indexed_representation(
    header: Option<&Header<'_>>,
    comps: &[jpeg2k::CoreImageComp],
    width: u32,
    height: u32,
    x0: u32,
    y0: u32,
) -> Option<IndexedRepresentation> {
    let Some(h) = header else {
        return Some((None, None));
    };
    let Some(table) = &h.palette else {
        return Some((None, None));
    };
    let maps = h
        .order
        .iter()
        .map(|&i| h.maps.get(i).copied())
        .collect::<Option<Vec<_>>>()?;
    if h.colours != 3
        || table.rows > 256
        || table.bits.iter().any(|bits| *bits != 8)
        || maps.len() < 3
        || maps[..3]
            .iter()
            .any(|map| map.component != maps[0].component || map.palette_column.is_none())
    {
        return Some((None, None));
    }
    let comp = comps.get(maps[0].component)?;
    let mut indices = Vec::with_capacity((width as usize).checked_mul(height as usize)?);
    for y in 0..height {
        for x in 0..width {
            let value = sample(comp, x, y, x0, y0)?;
            if usize::from(value) >= table.rows || value > 255 {
                return None;
            }
            indices.push(value as u8);
        }
    }
    let mut palette = [0u8; 768];
    for i in 0..table.rows {
        for c in 0..3 {
            let column = maps[c].palette_column?;
            palette[c * 256 + i] = *table.values.get(i * table.bits.len() + column)? as u8;
        }
    }
    Some((Some(palette), Some(indices)))
}

impl NativeImage {
    pub(crate) fn rgba8(&self) -> Option<Vec<u8>> {
        let n = (self.width as usize).checked_mul(self.height as usize)?;
        let mut out = Vec::with_capacity(n.checked_mul(4)?);
        let narrow = |v: u16| {
            if self.depth == BitDepth::Sixteen {
                (v >> 8) as u8
            } else {
                v as u8
            }
        };
        for i in 0..n {
            let r = narrow(*self.colours.first()?.get(i)?);
            let (g, b) = if self.colours.len() == 1 {
                (r, r)
            } else {
                (
                    narrow(*self.colours.get(1)?.get(i)?),
                    narrow(*self.colours.get(2)?.get(i)?),
                )
            };
            let a = self.alpha.as_ref().map_or(255, |a| narrow(a[i]));
            out.extend_from_slice(&[r, g, b, a]);
        }
        Some(out)
    }

    fn samples(&self, values: &[u16]) -> Samples {
        if self.depth == BitDepth::Sixteen {
            Samples::U16(values.to_vec().into())
        } else {
            Samples::U8(values.iter().map(|&v| v as u8).collect::<Vec<_>>().into())
        }
    }
}

pub fn document(bytes: &[u8], name: &str, budget: ImageBudget) -> Option<Document> {
    let native = decode(bytes, budget)?;
    let metadata_limit = usize::try_from(budget.max_alloc_bytes / 4)
        .unwrap_or(usize::MAX)
        .min(super::boxes::METADATA_LIMIT);
    let resources = super::boxes::document_metadata(bytes, metadata_limit)?;
    let retain_indexed = native.retain_indexed;
    let mut doc = build(native, name, &resources)?;
    if retain_indexed {
        doc.source.set_jpeg2000_indexed(Some(bytes.to_vec().into()));
    }
    Some(doc)
}

/// A Gray or RGB document from native planes: the 8-bit composite, the
/// 16-bit source planes when `native.depth` is 16, a retained palette, the
/// profile, and `resources` as its image resources. Shared with AVIF.
pub(crate) fn build(
    native: NativeImage,
    name: &str,
    resources: &[crate::ImageResource],
) -> Option<Document> {
    let rgba = native.rgba8()?;
    let mut doc = Document::from_rgba(name, native.width, native.height, &rgba);
    if !resources.is_empty() {
        doc.image_resources = crate::encode_image_resources(resources).into();
    }
    let gray = native.colours.len() == 1;
    if gray {
        doc.mode = ColorMode::Grayscale;
        let mut planes = native.samples(&native.colours[0]).narrow_to_u8();
        if let Some(alpha) = &native.alpha {
            planes.extend(native.samples(alpha).narrow_to_u8());
        }
        doc.composite
            .replace(PixelBuffer {
                width: native.width,
                height: native.height,
                channels: if native.alpha.is_some() { 2 } else { 1 },
                data: planes.into(),
            })
            .ok()?;
        doc.layers
            .last_mut()?
            .channels_mut()
            .retain(|c| c.id == 0 || (c.id == -1 && native.alpha.is_some()));
    }
    if native.depth == BitDepth::Sixteen {
        doc.depth = BitDepth::Sixteen;
        let mut flattened = Vec::new();
        let mut channels = Vec::new();
        for (i, plane) in native.colours.iter().enumerate() {
            flattened.extend_from_slice(plane);
            channels.push((i as i16, native.samples(plane)));
        }
        if let Some(alpha) = &native.alpha {
            flattened.extend_from_slice(alpha);
            channels.push((-1, native.samples(alpha)));
        }
        doc.source
            .set_native(
                Some(BitDepth::Sixteen),
                Some(SourcePlanes {
                    depth: BitDepth::Sixteen,
                    width: native.width,
                    height: native.height,
                    samples: Samples::U16(flattened.into()),
                }),
            )
            .ok()?;
        let rect = PsdRect {
            top: 0,
            left: 0,
            bottom: native.height as i32,
            right: native.width as i32,
        };
        doc.layers.last_mut()?.source_channels =
            Some(SourceChannels::new(BitDepth::Sixteen, rect, channels));
        doc.composite
            .set_signed_merged_alpha(native.alpha.is_some());
    }
    if let (Some(palette), Some(indices)) = (native.palette, native.indices) {
        doc.source
            .set_encoding(Some(ColorMode::Indexed), Some(palette))
            .ok()?;
        doc.source
            .set_native(
                None,
                Some(SourcePlanes {
                    depth: BitDepth::Eight,
                    width: native.width,
                    height: native.height,
                    samples: Samples::U8(indices.clone().into()),
                }),
            )
            .ok()?;
        let rect = PsdRect {
            top: 0,
            left: 0,
            bottom: native.height as i32,
            right: native.width as i32,
        };
        doc.layers.last_mut()?.source_channels = Some(SourceChannels::new(
            BitDepth::Eight,
            rect,
            vec![(0, Samples::U8(indices.into()))],
        ));
    }
    if let Some(icc) = native.icc {
        doc.source.set_working_profile(Some(icc.into()));
    }
    Some(doc)
}
