//! Document-aware JPEG 2000 encoding.
use super::native;
use crate::probe::ImageBudget;
use crate::save::{Raster, SaveOptions};
use jpeg2k::{ColorSpace, CoreImage, CoreImageComp, EncodeParameters, Image, ProgressionOrder};
use pictura_core::{BitDepth, ColorMode, Document, Samples};

fn component(w: u32, h: u32, bits: u32, alpha: bool, data: Vec<i32>) -> CoreImageComp {
    CoreImageComp {
        dx: 1,
        dy: 1,
        w,
        h,
        x0: 0,
        y0: 0,
        prec: bits,
        bpp: bits,
        sgnd: 0,
        resno_decoded: 0,
        factor: 0,
        alpha: u16::from(alpha),
        data,
    }
}

fn codestream(
    dimensions: (u32, u32),
    bits: u32,
    colours: usize,
    planes: Vec<Vec<i32>>,
    icc: &[u8],
    jp2: bool,
    options: &SaveOptions,
) -> Option<Vec<u8>> {
    let (w, h) = dimensions;
    let component_count = planes.len();
    let comps: Vec<_> = planes
        .into_iter()
        .enumerate()
        .map(|(i, data)| component(w, h, bits, i == colours, data))
        .collect();
    let image = Image::from_core_image(CoreImage {
        x0: 0,
        y0: 0,
        x1: w,
        y1: h,
        numcomps: comps.len() as u32,
        color_space: if colours == 1 {
            ColorSpace::Gray
        } else {
            ColorSpace::Srgb
        },
        comps,
        icc_profile_buf: icc.to_vec(),
        icc_profile_is_cielab: false,
    });
    let tile = match options.jpeg2000_tile_size {
        0 | 1 => 0,
        size => size.min(32768),
    };
    let minimum = if tile == 0 {
        w.min(h)
    } else {
        w.min(h).min(tile)
    };
    let progression = match options.jpeg2000_progression {
        1 => ProgressionOrder::Rlcp,
        2 => ProgressionOrder::Rpcl,
        3 => ProgressionOrder::Pcrl,
        4 => ProgressionOrder::Cprl,
        _ => ProgressionOrder::Lrcp,
    };
    let irreversible = match options.jpeg2000_wavelet {
        1 => false,
        2 => true,
        _ => !options.jpeg2000_lossless,
    };
    let rate = if options.jpeg2000_lossless {
        0.0
    } else if options.jpeg2000_target_kib > 0 {
        let raw = f64::from(w) * f64::from(h) * f64::from(bits) / 8.0 * component_count as f64;
        (raw / (f64::from(options.jpeg2000_target_kib) * 1024.0)).max(1.0) as f32
    } else {
        1.0 + f32::from(100 - options.jpeg2000_quality.min(100)) * 0.3
    };
    let mut params = EncodeParameters::new()
        .num_resolutions((u32::BITS - minimum.leading_zeros()).min(6))
        .irreversible(irreversible)
        .progression_order(progression)
        .layer_rate(rate);
    if tile != 0 {
        params = params.tile_size(tile, tile);
    }
    if jp2 {
        image.encode_jp2(params).ok()
    } else {
        image.encode(params).ok()
    }
}

fn add_box(out: &mut Vec<u8>, kind: &[u8; 4], body: &[u8]) -> Option<()> {
    let len = u32::try_from(body.len().checked_add(8)?).ok()?;
    out.extend_from_slice(&len.to_be_bytes());
    out.extend_from_slice(kind);
    out.extend_from_slice(body);
    Some(())
}

fn channel_def(colours: usize) -> Vec<u8> {
    let mut def = Vec::new();
    def.extend_from_slice(&((colours + 1) as u16).to_be_bytes());
    for i in 0..colours {
        def.extend_from_slice(&(i as u16).to_be_bytes());
        def.extend_from_slice(&0u16.to_be_bytes());
        def.extend_from_slice(&((i + 1) as u16).to_be_bytes());
    }
    def.extend_from_slice(&(colours as u16).to_be_bytes());
    def.extend_from_slice(&1u16.to_be_bytes());
    def.extend_from_slice(&0u16.to_be_bytes());
    def
}

fn ensure_icc_alpha(mut output: Vec<u8>, colours: usize) -> Option<Vec<u8>> {
    let pos = output.windows(4).position(|w| w == b"jp2h")?;
    let at = pos.checked_sub(4)?;
    let len = u32::from_be_bytes(output.get(at..pos)?.try_into().ok()?) as usize;
    let end = at.checked_add(len)?;
    if end > output.len() || len < 8 {
        return None;
    }
    let mut child = pos + 4;
    while child < end {
        let n = u32::from_be_bytes(output.get(child..child + 4)?.try_into().ok()?) as usize;
        if n < 8 || child.checked_add(n)? > end {
            return None;
        }
        if output.get(child + 4..child + 8)? == b"cdef" {
            return Some(output);
        }
        child += n;
    }
    let mut boxed = Vec::new();
    add_box(&mut boxed, b"cdef", &channel_def(colours))?;
    output[at..pos].copy_from_slice(
        &u32::try_from(len.checked_add(boxed.len())?)
            .ok()?
            .to_be_bytes(),
    );
    output.splice(end..end, boxed);
    Some(output)
}

fn created_indexed(
    doc: &Document,
    raster: &Raster,
    icc: &[u8],
    options: &SaveOptions,
) -> Option<Vec<u8>> {
    if !crate::gif_indexed_source_is_current(doc) {
        return None;
    }
    let palette = raster.palette.as_ref()?;
    let indices = raster.indices.as_ref()?;
    let (count, transparent) = crate::indexed_metadata(doc);
    if indices.iter().any(|&i| usize::from(i) >= count) {
        return None;
    }
    let stream = codestream(
        (raster.width, raster.height),
        8,
        1,
        vec![indices.iter().map(|&v| i32::from(v)).collect()],
        &[],
        false,
        options,
    )?;
    let mut out = Vec::new();
    add_box(&mut out, b"jP  ", b"\r\n\x87\n")?;
    add_box(&mut out, b"ftyp", b"jp2 \0\0\0\0jp2 ")?;
    let mut h = Vec::new();
    let mut ihdr = Vec::new();
    ihdr.extend_from_slice(&raster.height.to_be_bytes());
    ihdr.extend_from_slice(&raster.width.to_be_bytes());
    ihdr.extend_from_slice(&1u16.to_be_bytes());
    ihdr.extend_from_slice(&[7, 7, 0, 0]);
    add_box(&mut h, b"ihdr", &ihdr)?;
    let mut colr = if icc.is_empty() {
        vec![1, 0, 0, 0, 0, 0, 16]
    } else {
        let mut v = vec![2, 0, 0];
        v.extend_from_slice(icc);
        v
    };
    add_box(&mut h, b"colr", &colr)?;
    colr.clear();
    let columns = if transparent.is_some() { 4 } else { 3 };
    let mut pclr = Vec::new();
    pclr.extend_from_slice(&(count as u16).to_be_bytes());
    pclr.push(columns);
    pclr.extend(std::iter::repeat_n(7u8, columns as usize));
    for i in 0..count {
        for c in 0..3 {
            pclr.push(palette[c * 256 + i]);
        }
        if let Some(t) = transparent {
            pclr.push(if i == usize::from(t) { 0 } else { 255 });
        }
    }
    add_box(&mut h, b"pclr", &pclr)?;
    let mut cmap = Vec::new();
    for i in 0..columns {
        cmap.extend_from_slice(&[0, 0, 1, i]);
    }
    add_box(&mut h, b"cmap", &cmap)?;
    if transparent.is_some() {
        add_box(&mut h, b"cdef", &channel_def(3))?;
    }
    add_box(&mut out, b"jp2h", &h)?;
    add_box(&mut out, b"jp2c", &stream)?;
    Some(out)
}

fn next_box(bytes: &[u8], at: usize) -> Option<(usize, usize)> {
    let len = u32::from_be_bytes(bytes.get(at..at.checked_add(4)?)?.try_into().ok()?);
    let (header, len) = match len {
        0 => (8, bytes.len().checked_sub(at)?),
        1 => (
            16,
            usize::try_from(u64::from_be_bytes(
                bytes.get(at + 8..at + 16)?.try_into().ok()?,
            ))
            .ok()?,
        ),
        n => (8, n as usize),
    };
    let end = at.checked_add(len)?;
    if len < header || end > bytes.len() {
        return None;
    }
    Some((header, end))
}

fn replace_color(bytes: &[u8], colors: usize, icc: &[u8]) -> Option<Vec<u8>> {
    let mut result = Vec::new();
    let mut at = 0;
    while at < bytes.len() {
        let (header, end) = next_box(bytes, at)?;
        if bytes.get(at + 4..at + 8)? != b"jp2h" {
            result.extend_from_slice(&bytes[at..end]);
        } else {
            let mut children = Vec::new();
            let body = &bytes[at + header..end];
            let mut child = 0;
            while child < body.len() {
                let (_, child_end) = next_box(body, child)?;
                if body.get(child + 4..child + 8)? == b"colr" {
                    let color = if icc.is_empty() {
                        vec![1, 0, 0, 0, 0, 0, if colors == 1 { 17 } else { 16 }]
                    } else {
                        let mut v = vec![2, 0, 0];
                        v.extend_from_slice(icc);
                        v
                    };
                    add_box(&mut children, b"colr", &color)?;
                } else {
                    children.extend_from_slice(&body[child..child_end]);
                }
                child = child_end;
            }
            add_box(&mut result, b"jp2h", &children)?;
        }
        at = end;
    }
    Some(result)
}

fn is_builtin_srgb(icc: &[u8]) -> bool {
    let mut builtin = pictura_color::Profile::srgb().to_icc();
    if icc.len() != builtin.len() || icc.len() < 100 {
        return false;
    }
    let mut candidate = icc.to_vec();
    for range in [24..36, 84..100] {
        builtin[range.clone()].fill(0);
        candidate[range].fill(0);
    }
    candidate == builtin
}

fn retained(doc: &Document, raster: &Raster, icc: &[u8]) -> Option<Vec<u8>> {
    let bytes = doc.source.jpeg2000_indexed().as_ref()?.as_slice();
    let original = native::decode(bytes, ImageBudget::default())?;
    let original_icc = original.icc.as_deref().unwrap_or(&[]);
    let working = doc
        .source
        .working_profile()
        .as_ref()
        .map_or(&[][..], |p| p.as_slice());
    let srgb_equivalent = original.colours.len() == 3
        && original_icc.is_empty()
        && working.is_empty()
        && is_builtin_srgb(icc);
    if !original.retain_indexed
        || (!working.is_empty() && working != original_icc)
        || (!icc.is_empty() && !srgb_equivalent && (icc != original_icc || icc != working))
        || original.width != doc.width
        || original.height != doc.height
        || original.depth != doc.document_bit_depth()
    {
        return None;
    }
    if original.indices.is_some() {
        if doc.source.mode() != Some(ColorMode::Indexed)
            || original.palette != doc.source.palette()
            || original.indices.as_deref() != raster.indices.as_deref()
            || original.rgba8()? != raster.rgba
        {
            return None;
        }
    } else {
        let expected = if original.colours.len() == 1 {
            ColorMode::Grayscale
        } else {
            ColorMode::Rgb
        };
        if doc.document_color_mode() != expected {
            return None;
        }
        if original.rgba8()? != raster.rgba {
            return None;
        }
        if original.depth == BitDepth::Sixteen {
            let Samples::U16(values) = &doc.source.planes().as_ref()?.samples else {
                return None;
            };
            let flattened: Vec<u16> = original
                .colours
                .iter()
                .chain(original.alpha.iter())
                .flat_map(|p| p.iter().copied())
                .collect();
            if values.as_slice() != flattened {
                return None;
            }
        }
    }
    if original_icc == icc {
        Some(bytes.to_vec())
    } else {
        replace_color(bytes, original.colours.len(), icc)
    }
}

pub(crate) fn document(
    doc: &Document,
    raster: &Raster,
    icc: Option<&[u8]>,
    jp2: bool,
    options: &SaveOptions,
) -> Option<Vec<u8>> {
    let mut output = document_pixels(doc, raster, icc, jp2, options)?;
    if jp2 && options.jpeg2000_explicit {
        append_metadata(&mut output, doc, options)?;
    }
    Some(output)
}

fn document_pixels(
    doc: &Document,
    raster: &Raster,
    icc: Option<&[u8]>,
    jp2: bool,
    options: &SaveOptions,
) -> Option<Vec<u8>> {
    let n = (doc.width as usize).checked_mul(doc.height as usize)?;
    if n == 0 {
        return None;
    }
    let icc = icc.unwrap_or(&[]);
    let gray = doc.document_color_mode() == ColorMode::Grayscale;
    let colours = if gray { 1 } else { 3 };
    if !icc.is_empty() {
        let expected = if gray { &b"GRAY"[..] } else { &b"RGB "[..] };
        if !jp2 || icc.get(16..20)? != expected || pictura_color::Profile::from_icc(icc).is_err() {
            return None;
        }
    }
    if jp2 && options.jpeg2000_transparency {
        let automatic_coding = options.jpeg2000_lossless
            && options.jpeg2000_tile_size == 0
            && options.jpeg2000_progression == 0
            && options.jpeg2000_wavelet == 0;
        if automatic_coding {
            if let Some(bytes) = retained(doc, raster, icc) {
                return Some(bytes);
            }
        }
        if options.jpeg2000_lossless {
            if let Some(bytes) = created_indexed(doc, raster, icc, options) {
                return Some(bytes);
            }
        }
    }
    let native = doc
        .source
        .planes()
        .as_ref()
        .and_then(|store| match &store.samples {
            Samples::U16(v)
                if store.depth == BitDepth::Sixteen
                    && v.len() >= colours * n
                    && doc.source.mode().is_none() =>
            {
                Some(v.as_slice())
            }
            _ => None,
        });
    let bits = if native.is_some() { 16 } else { 8 };
    let max = if bits == 16 { 65535u32 } else { 255u32 };
    let has_alpha = if let Some(v) = native {
        v.len() >= (colours + 1) * n
    } else {
        raster.rgba.as_chunks::<4>().0.iter().any(|p| p[3] != 255)
    };
    let keep_alpha = jp2 && options.jpeg2000_transparency;
    let count = colours + usize::from(keep_alpha && has_alpha);
    let mut planes = vec![Vec::with_capacity(n); count];
    for i in 0..n {
        let alpha = if let Some(v) = native {
            if has_alpha {
                u32::from(v[colours * n + i])
            } else {
                max
            }
        } else {
            u32::from(raster.rgba[i * 4 + 3])
        };
        for c in 0..colours {
            let value = if let Some(v) = native {
                u32::from(v[c * n + i])
            } else if gray {
                u32::from(raster.rgba[i * 4])
            } else {
                u32::from(raster.rgba[i * 4 + c])
            };
            planes[c].push(if keep_alpha {
                value
            } else {
                (value * alpha + max * (max - alpha) + max / 2) / max
            } as i32);
        }
        if count > colours {
            planes[colours].push(alpha as i32);
        }
    }
    let encoded = codestream(
        (doc.width, doc.height),
        bits,
        colours,
        planes,
        icc,
        jp2,
        options,
    )?;
    if keep_alpha && has_alpha && !icc.is_empty() {
        ensure_icc_alpha(encoded, colours)
    } else {
        Some(encoded)
    }
}

fn append_metadata(output: &mut Vec<u8>, doc: &Document, options: &SaveOptions) -> Option<()> {
    use super::boxes::{exif_tiff, exif_uuid, EXIF_UUID, METADATA_LIMIT, XMP_UUID};
    let resources = if options.jpeg2000_xmp || options.jpeg2000_exif {
        crate::decode_image_resources(doc)
    } else {
        Vec::new()
    };
    let mut metadata = Vec::new();
    let mut payload_bytes = 0usize;
    for (enabled, ids, uuid) in [
        (options.jpeg2000_xmp, &[crate::XMP_METADATA][..], XMP_UUID),
        (
            options.jpeg2000_exif,
            &[crate::EXIF_DATA_1, crate::EXIF_DATA_3][..],
            EXIF_UUID,
        ),
    ] {
        if !enabled {
            continue;
        }
        let data = resources
            .iter()
            .filter(|r| ids.contains(&r.id))
            .find_map(|r| {
                if uuid == EXIF_UUID {
                    exif_tiff(&r.data)
                } else {
                    (!r.data.is_empty()).then_some(r.data.as_slice())
                }
            });
        if let Some(data) = data {
            payload_bytes = payload_bytes.checked_add(data.len())?;
            if payload_bytes > METADATA_LIMIT {
                return None;
            }
            let mut payload = uuid.to_vec();
            payload.extend_from_slice(data);
            add_box(&mut metadata, b"uuid", &payload)?;
        }
    }
    let mut offset = 0usize;
    let mut stream_at = None;
    while offset < output.len() {
        let len = u32::from_be_bytes(output.get(offset..offset + 4)?.try_into().ok()?);
        let kind = output.get(offset + 4..offset + 8)?;
        let (header, end) = match len {
            0 => (8, output.len()),
            1 => (
                16,
                offset.checked_add(
                    usize::try_from(u64::from_be_bytes(
                        output.get(offset + 8..offset + 16)?.try_into().ok()?,
                    ))
                    .ok()?,
                )?,
            ),
            n => (8, offset.checked_add(n as usize)?),
        };
        if end > output.len() || end < offset.checked_add(header)? {
            return None;
        }
        if kind == b"jp2c" && stream_at.is_none() {
            stream_at = Some(offset);
        }
        let uuid = output.get(offset + header..end).and_then(|v| v.get(..16));
        let replace = kind == b"uuid" && matches!(uuid, Some(v) if v == XMP_UUID || exif_uuid(v));
        if replace {
            output.drain(offset..end);
        } else {
            offset = end;
        }
    }
    let stream_at = stream_at?;
    if !metadata.is_empty() {
        output.len().checked_add(metadata.len())?;
        output.splice(stream_at..stream_at, metadata);
    }
    Some(())
}
