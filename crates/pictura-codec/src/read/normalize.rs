use super::*;

/// Fallback for an Indexed document's palette; unreachable because `palette_from` errors on a malformed Indexed palette before conversion.
const EMPTY_PALETTE: [u8; 768] = [0; 768];

/// Apply the incoming-profile policy of the file's colour model: the Gray
/// policy to a Grayscale file, otherwise the RGB pass (a normalized CMYK or
/// other source mode had its own pass in [`normalize`]).
pub(super) fn apply_open_policy(
    doc: Document,
    header_mode: ColorMode,
    options: &OpenOptions,
) -> Document {
    if header_mode == ColorMode::Grayscale {
        return crate::gray_profile::apply_gray_policy(
            doc,
            options.gray_policy.unwrap_or(options.policy),
            options.working_gray.as_deref(),
            options.conversion,
        );
    }
    crate::icc::apply_icc_policy_with_options(doc, options.policy, options.conversion)
}

/// Normalize a non-RGB document to the engine's working mode. Grayscale and RGB
/// pass through untouched; Bitmap/Indexed/CMYK/Lab become RGB, record the source
/// mode, and convert every color plane (composite and every layer, including a
/// grouped layer's descendants).
pub(super) fn normalize(
    mut doc: Document,
    header_mode: ColorMode,
    depth: u16,
    palette: Option<&[u8; 768]>,
    options: &OpenOptions,
    bitmap_composite_decoded: bool,
) -> Result<Document, PsdError> {
    cancel::check()?;
    if matches!(header_mode, ColorMode::Grayscale | ColorMode::Rgb) {
        return Ok(doc);
    }
    if doc.source.multichannel_plates() {
        crate::multichannel::complete_plate_display(&mut doc);
        cancel::check()?;
        doc.composite
            .replace(crate::multichannel::multichannel_preview_cancellable(&doc)?)
            .expect("valid plate preview");
        doc.mode = ColorMode::Rgb;
        return Ok(doc);
    }
    if header_mode == ColorMode::Lab {
        crate::color_mode::retain_lab_layer_planes(&mut doc.layers, depth);
    }
    if header_mode == ColorMode::Cmyk {
        crate::color_mode::retain_cmyk_layer_planes(&mut doc.layers, depth);
    }
    if header_mode == ColorMode::Indexed {
        crate::color_mode::retain_indexed_layer_planes(&mut doc.layers, depth);
    }
    let palette = palette.unwrap_or(&EMPTY_PALETTE);

    let embedded_cmyk = if header_mode == ColorMode::Cmyk {
        crate::icc::cmyk_profile_from_resources(&doc)
    } else {
        None
    };
    let working_cmyk = options
        .working_cmyk
        .as_deref()
        .and_then(|bytes| Profile::from_icc(bytes).ok());
    let cmyk_policy = options.cmyk_policy.unwrap_or(options.policy);
    let decode_profile = if cmyk_policy == Policy::Off {
        None
    } else {
        embedded_cmyk.as_ref().or(working_cmyk.as_ref())
    };

    let indexed_clear = if header_mode == ColorMode::Indexed {
        crate::indexed_metadata(&doc).1
    } else {
        None
    };
    if !bitmap_composite_decoded {
        let buffer = doc.composite.buffer();
        let cancellable = pictura_core::job::current().is_some();
        let converted = if header_mode == ColorMode::Indexed && cancellable {
            indexed_cancellable(buffer, palette, indexed_clear)?
        } else if header_mode == ColorMode::Indexed {
            let plane = buffer.width as usize * buffer.height as usize;
            let indices = &buffer.data[..plane];
            let mut converted = crate::indexed_working_buffer(
                buffer.width,
                buffer.height,
                indices,
                palette,
                indexed_clear,
            );
            if buffer.channels > 1 {
                let alpha = &buffer.data[plane..2 * plane];
                let mut data = converted.data[..3 * plane].to_vec();
                data.extend(alpha.iter().zip(indices).map(|(&a, &i)| {
                    if Some(i) == indexed_clear {
                        0
                    } else {
                        a
                    }
                }));
                converted.channels = 4;
                converted.data = data.into();
            }
            converted
        } else {
            let ink_preview = (header_mode == ColorMode::Duotone
                && doc.layers.is_empty()
                && doc.composite.merged_output())
            .then(|| crate::decode_ado(&doc.color_mode_data))
            .flatten()
            .and_then(|spec| {
                crate::duotone_preview(buffer.width, buffer.height, &buffer.data, &spec)
            });
            if let Some(preview) = ink_preview {
                preview
            } else {
                convert_pixels(
                    buffer.clone(),
                    header_mode,
                    depth,
                    Some(palette),
                    decode_profile,
                    options.conversion,
                )?
            }
        };
        doc.composite.replace(converted).expect("valid composite");
    }
    for layer in &mut doc.layers {
        crate::color_mode::convert_layer_color_channels(
            layer,
            header_mode,
            palette,
            decode_profile,
            options.conversion,
        )?;
    }
    if let Some(clear) = indexed_clear {
        crate::indexed_metadata::restore_layer_transparency(&mut doc.layers, clear)?;
    }
    doc.mode = ColorMode::Rgb;
    doc.depth = BitDepth::Eight;
    doc.source
        .set_encoding(
            Some(header_mode),
            (header_mode == ColorMode::Indexed).then_some(*palette),
        )
        .expect("validated source encoding");
    if header_mode == ColorMode::Indexed {
        doc.color_mode_data.clear();
    }
    if header_mode == ColorMode::Cmyk {
        doc.source.set_working_profile(None);
        match cmyk_policy {
            Policy::Off => {
                crate::icc::set_icc_resource(&mut doc, None);
                doc.source.set_original_profile(None);
            }
            Policy::Preserve => {
                doc.source.set_original_profile(None);
                // An untagged CMYK file is treated as the working CMYK; attach
                // the working profile so a save re-encodes consistently. An
                // embedded profile is kept byte-for-byte.
                if embedded_cmyk.is_none() {
                    if let Some(working) = working_cmyk.as_ref() {
                        let icc = working.to_icc();
                        crate::icc::set_icc_resource(&mut doc, Some(&icc));
                    }
                }
            }
            Policy::Convert => {
                let source_bytes = crate::icc::icc_resource_bytes(&doc);
                if let (Some(src), Some(dst)) = (embedded_cmyk.as_ref(), working_cmyk.as_ref()) {
                    crate::color_mode::convert_retained_cmyk(
                        &mut doc,
                        src,
                        dst,
                        options.conversion,
                    );
                    let icc = dst.to_icc();
                    crate::icc::set_icc_resource(&mut doc, Some(&icc));
                } else if let Some(dst) = working_cmyk.as_ref() {
                    let icc = dst.to_icc();
                    crate::icc::set_icc_resource(&mut doc, Some(&icc));
                } else if let Some(src) = embedded_cmyk.as_ref() {
                    let icc = src.to_icc();
                    crate::icc::set_icc_resource(&mut doc, Some(&icc));
                } else {
                    crate::icc::set_icc_resource(&mut doc, None);
                }
                doc.source
                    .set_original_profile(source_bytes.map(Into::into));
            }
        }
        // A Convert pass rewrites 8-bit plates and regenerates RGB in the
        // destination profile. Native-depth plates remain in the source space.
        let profile = if cmyk_policy == Policy::Convert && depth == 8 {
            working_cmyk.as_ref().or(decode_profile)
        } else {
            decode_profile
        };
        if let Some(profile) = profile {
            use pictura_color::Intent;
            doc.source.set_cmyk_read(pictura_core::CmykReadSettings {
                profile: profile.to_icc().into(),
                intent: match options.conversion.intent {
                    Intent::Perceptual => 0,
                    Intent::RelativeColorimetric => 1,
                    Intent::Saturation => 2,
                    Intent::AbsoluteColorimetric => 3,
                },
                black_point_compensation: options.conversion.black_point_compensation,
                dither: options.conversion.dither,
            });
        }
    }
    cancel::check()?;
    Ok(doc)
}

/// Convert a composite's color planes to planar RGB.
pub(super) fn convert_pixels(
    buf: PixelBuffer,
    mode: ColorMode,
    depth: u16,
    palette: Option<&[u8; 768]>,
    cmyk_profile: Option<&Profile>,
    options: ConversionOptions,
) -> Result<PixelBuffer, PsdError> {
    use crate::color_mode::*;
    let convert = |plane: &[u8]| match mode {
        ColorMode::Bitmap => gray_to_rgb(plane),
        ColorMode::Indexed => indexed_to_rgb(plane, palette.unwrap_or(&EMPTY_PALETTE)),
        ColorMode::Cmyk => cmyk_profile
            .and_then(|profile| cmyk_to_rgb_with_profile(plane, profile, options))
            .unwrap_or_else(|| cmyk_to_rgb(plane)),
        ColorMode::Lab => lab_to_rgb(plane),
        ColorMode::Duotone => gray_to_rgb(plane),
        ColorMode::Multichannel if buf.channels == 1 => gray_to_rgb(plane),
        ColorMode::Multichannel => cmy_to_rgb(plane),
        ColorMode::Grayscale | ColorMode::Rgb => plane.to_vec(),
    };
    let job = pictura_core::job::current();
    let data = if mode == ColorMode::Bitmap && depth == 1 {
        if job.is_some() {
            bitmap_cancellable(&buf)?
        } else {
            bitmap_rows_to_rgb(&buf.data, buf.width as usize, buf.height as usize)
        }
    } else if job.is_some() {
        let plane = buf.pixel_count();
        let planes = convert_rgb_chunks(
            plane,
            buf.channels as usize,
            |c, at, out| {
                buf.data.read_into(c * plane + at, out);
            },
            convert,
        )?;
        flatten_rgb(planes, 0)?
    } else {
        convert(&buf.data)
    };
    Ok(PixelBuffer {
        width: buf.width,
        height: buf.height,
        channels: 3,
        data: data.into(),
    })
}

fn flatten_rgb(planes: [Vec<u8>; 3], extra: usize) -> Result<Vec<u8>, PsdError> {
    let mut packed = Vec::new();
    let len = planes[0]
        .len()
        .checked_mul(3)
        .and_then(|n| n.checked_add(extra))
        .ok_or_else(|| PsdError::Invalid("converted composite size overflow".into()))?;
    cancel::reserve(&mut packed, len)?;
    for channel in planes {
        for chunk in channel.chunks(4096) {
            cancel::check()?;
            packed.extend_from_slice(chunk);
        }
    }
    Ok(packed)
}

fn bitmap_cancellable(buf: &PixelBuffer) -> Result<Vec<u8>, PsdError> {
    let (width, height) = (buf.width as usize, buf.height as usize);
    let stride = width.div_ceil(8);
    let plane = width * height;
    let mut data = cancel::zeroed(plane * 3)?;
    for row in 0..height {
        for start in (0..width).step_by(4096) {
            cancel::check()?;
            let n = (width - start).min(4096);
            let mut raw = vec![0; n.div_ceil(8)];
            buf.data.read_into(row * stride + start / 8, &mut raw);
            let rgb = crate::color_mode::bitmap_rows_to_rgb(&raw, n, 1);
            for (c, band) in rgb.chunks_exact(n).enumerate() {
                let at = c * plane + row * width + start;
                data[at..at + n].copy_from_slice(band);
            }
        }
    }
    Ok(data)
}

fn indexed_cancellable(
    buf: &PixelBuffer,
    palette: &[u8; 768],
    transparent: Option<u8>,
) -> Result<PixelBuffer, PsdError> {
    let n = buf.pixel_count();
    let with_alpha = buf.channels > 1 || transparent.is_some();
    let rgb = crate::color_mode::convert_rgb_chunks(
        n,
        1,
        |_, at, out| {
            buf.data.read_into(at, out);
        },
        |indices| crate::indexed_to_rgb(indices, palette),
    )?;
    let mut data = flatten_rgb(rgb, if with_alpha { n } else { 0 })?;
    if with_alpha {
        for start in (0..n).step_by(4096) {
            cancel::check()?;
            let count = (n - start).min(4096);
            let mut indices = [0; 4096];
            buf.data.read_into(start, &mut indices[..count]);
            let mut alpha = [255; 4096];
            if buf.channels > 1 {
                buf.data.read_into(n + start, &mut alpha[..count]);
            }
            data.extend(indices[..count].iter().zip(alpha).map(|(&i, a)| {
                if Some(i) == transparent {
                    0
                } else {
                    a
                }
            }));
        }
    }
    Ok(PixelBuffer {
        width: buf.width,
        height: buf.height,
        channels: if with_alpha { 4 } else { 3 },
        data: data.into(),
    })
}
