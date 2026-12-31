//! The incoming-profile policies an open applies, per colour model, and the
//! raster profile pass.
use super::*;

/// The open options the view's Color Settings give. A one-shot warning answer
/// replaces every model's policy: it was asked about this file's own model.
pub(in crate::cxxqt_object) fn view_open_options(
    rust: &PictureViewRust,
    answer: Option<Policy>,
) -> pictura_codec::OpenOptions {
    let policy = |stored: Policy| answer.unwrap_or(stored);
    pictura_codec::OpenOptions {
        policy: policy(rust.colors.color_policy()),
        cmyk_policy: Some(policy(rust.colors.cmyk_policy())),
        gray_policy: Some(policy(rust.colors.gray_policy())),
        working_cmyk: Some(rust.colors.working_cmyk().clone()),
        working_gray: Some(rust.colors.working_gray().clone()),
        conversion: rust.colors.conversion_options(),
        skip_layered_merged: true,
        source: None,
    }
}

/// The application's default open options for one policy: the bundled coated
/// CMYK and Gray Gamma 2.2, the Color Settings defaults.
pub(in crate::cxxqt_object) fn open_options(policy: Policy) -> pictura_codec::OpenOptions {
    pictura_codec::OpenOptions {
        policy,
        working_cmyk: Some(pictura_codec::Profile::coated_cmyk().to_icc()),
        working_gray: Some(pictura_codec::Profile::gray_gamma22().to_icc()),
        skip_layered_merged: true,
        ..pictura_codec::OpenOptions::default()
    }
}

/// Apply a raster's embedded profile under the policy of its model: an RGB
/// profile under the RGB policy, a Gray one under the Gray policy.
pub(super) fn apply_raster_policy(
    doc: &mut Document,
    bytes: &[u8],
    options: &pictura_codec::OpenOptions,
) {
    apply_raster_profile(doc, bytes, options.policy, options.conversion);
    let gray = options.gray_policy.unwrap_or(options.policy);
    convert_gray_tagged_raster(doc, bytes, gray, options.conversion);
}

/// Apply a raster's embedded RGB ICC profile under the incoming policy. A
/// CMYK profile is not applied to the decoded RGB bytes; Qt has already
/// produced RGB values and the profile cannot describe them.
pub(super) fn apply_raster_profile(
    doc: &mut Document,
    bytes: &[u8],
    policy: Policy,
    options: pictura_codec::ConversionOptions,
) {
    let probe = pictura_codec::probe_raster_profile(bytes);
    let Some(icc) = probe.embedded else {
        return;
    };
    if probe.is_srgb || probe.channels != Some(3) {
        return;
    }
    match policy {
        Policy::Preserve => doc.source.set_working_profile(Some(icc.into())),
        Policy::Convert => {
            doc.source.set_working_profile(Some(icc.clone().into()));
            let _ =
                pictura_codec::convert_document_with(doc, &pictura_codec::Profile::srgb(), options);
            doc.source.set_original_profile(Some(icc.into()));
        }
        Policy::Off => {}
    }
}

/// A Gray-tagged raster decoded to RGB cannot keep its Gray profile, so unless
/// the policy is Off its gray values are converted through that profile to
/// sRGB and the profile is recorded as the original.
pub(super) fn convert_gray_tagged_raster(
    doc: &mut Document,
    bytes: &[u8],
    policy: Policy,
    options: pictura_codec::ConversionOptions,
) {
    if policy == Policy::Off || doc.mode != ColorMode::Rgb || doc.source.mode().is_some() {
        return;
    }
    let probe = pictura_codec::probe_raster_profile(bytes);
    let Some(icc) = probe.embedded else {
        return;
    };
    if probe.channels != Some(1) {
        return;
    }
    let Ok(src) = pictura_codec::Profile::from_icc(&icc) else {
        return;
    };
    let ramp: Vec<u8> = (0..=255).collect();
    let Ok(rgb) = pictura_codec::convert_space(
        &src,
        &pictura_codec::Profile::srgb(),
        &ramp,
        options.intent,
        options.black_point_compensation,
    ) else {
        return;
    };
    let lut = |channel: usize, gray: u8| rgb[usize::from(gray) * 3 + channel];
    let n = doc.width as usize * doc.height as usize;
    if doc.composite.pixel_count() == n && doc.composite.channels >= 3 {
        doc.composite.edit_data_slice(|data| {
            let gray = data[..n].to_vec();
            for channel in 0..3 {
                for (out, &g) in data[channel * n..(channel + 1) * n].iter_mut().zip(&gray) {
                    *out = lut(channel, g);
                }
            }
        });
    }
    for layer in &mut doc.layers {
        let Some(gray) = layer.channels().iter().find(|c| c.id == 0) else {
            continue;
        };
        let gray = gray.data.to_vec();
        for channel in layer
            .channels_mut()
            .iter_mut()
            .filter(|c| (0..3).contains(&c.id))
        {
            let c = channel.id as usize;
            channel.data = gray.iter().map(|&g| lut(c, g)).collect::<Vec<u8>>().into();
        }
    }
    doc.source.set_original_profile(Some(icc.into()));
}

/// Convert placed sRGB pixels to a 32-bit document's own profile, whose
/// numbers its layers hold. Without this an import into a linear document
/// shows far too bright.
pub(in crate::cxxqt_object) fn placed_in_document_space(
    doc: &Document,
    rgba: Vec<u8>,
    width: u32,
    height: u32,
) -> Vec<u8> {
    if !pictura_render::supports_hdr_scene(doc) {
        return rgba;
    }
    let Some(profile) = doc
        .source
        .working_profile()
        .as_deref()
        .and_then(|icc| pictura_codec::Profile::from_icc(icc).ok())
    else {
        return rgba;
    };
    if doc.mode == ColorMode::Grayscale {
        let gray = pictura_codec::Profile::s_gray();
        let Some(lookup) = pictura_color::gray_lookup(&gray, &profile) else {
            return rgba;
        };
        let mut rgba = rgba;
        for pixel in rgba.as_chunks_mut::<4>().0 {
            let [r, g, b] = [pixel[0], pixel[1], pixel[2]].map(u32::from);
            let luma = (299 * r + 587 * g + 114 * b + 500) / 1000;
            pixel[..3].fill(lookup[luma as usize]);
        }
        return rgba;
    }
    let mut image = Document::from_rgba("place", width, height, &rgba);
    if !pictura_codec::convert_document_with(
        &mut image,
        &profile,
        pictura_codec::ConversionOptions::default(),
    ) {
        return rgba;
    }
    pictura_render::planar::buffer_to_rgba_bytes(image.composite.buffer())
}
