//! Native JPEG 2000 and AVIF open, and their incoming-profile handling.
use super::*;

pub(super) fn open(
    bytes: &[u8],
    name: &str,
    policy: Policy,
    options: pictura_codec::ConversionOptions,
) -> Option<Document> {
    let (budget, _) = open_budget();
    let doc = pictura_codec::decode_jpeg2000_document(bytes, name, budget)?;
    apply_policy(doc, name, policy, options)
}

/// Open an AVIF (#1834): native depth and profile, as JPEG 2000.
pub(super) fn open_avif(
    bytes: &[u8],
    name: &str,
    policy: Policy,
    options: pictura_codec::ConversionOptions,
) -> Option<Document> {
    let (budget, _) = open_budget();
    let doc = pictura_codec::decode_avif_document(bytes, name, budget)?;
    apply_policy(doc, name, policy, options)
}

/// Apply the incoming profile policy to a natively decoded Gray or RGB
/// document whose working profile is the file's own.
fn apply_policy(
    mut doc: Document,
    name: &str,
    policy: Policy,
    options: pictura_codec::ConversionOptions,
) -> Option<Document> {
    let profile = doc.source.working_profile().as_deref().map(|p| p.to_vec());
    match (policy, profile) {
        (Policy::Off, _) => {
            let retained = doc.source.jpeg2000_indexed().clone();
            doc.source.set_working_profile(None);
            doc.source.set_jpeg2000_indexed(retained);
        }
        (Policy::Convert, Some(icc)) => {
            let src = pictura_codec::Profile::from_icc(&icc).ok()?;
            if doc.document_color_mode() == ColorMode::Grayscale {
                doc = gray_to_rgb(&doc, name, &src, options)?;
            } else if !src.is_srgb()
                && !pictura_codec::convert_document_with(
                    &mut doc,
                    &pictura_codec::Profile::srgb(),
                    options,
                )
            {
                return None;
            }
            doc.source.set_original_profile(Some(icc.into()));
        }
        _ => {}
    }
    Some(doc)
}

fn gray_to_rgb(
    doc: &Document,
    name: &str,
    src: &pictura_codec::Profile,
    options: pictura_codec::ConversionOptions,
) -> Option<Document> {
    let n = (doc.width as usize).checked_mul(doc.height as usize)?;
    let high = doc.document_bit_depth() == BitDepth::Sixteen;
    let source = if high {
        let Samples::U16(values) = &doc.source.planes().as_ref()?.samples else {
            return None;
        };
        values.get(..n)?.to_vec()
    } else {
        doc.composite
            .data
            .get(..n)?
            .iter()
            .map(|&v| u16::from(v) * 257)
            .collect()
    };
    let rgb = pictura_color::convert_space_16(
        src,
        &pictura_codec::Profile::srgb(),
        &source,
        options.intent,
        options.black_point_compensation,
    )
    .ok()?;
    let alpha = if high {
        match &doc.source.planes().as_ref()?.samples {
            Samples::U16(values) => values.get(n..2 * n).map(|p| p.to_vec()),
            _ => None,
        }
    } else if doc.composite.channels == 2 {
        Some(
            doc.composite
                .data
                .get(n..2 * n)?
                .iter()
                .map(|&v| u16::from(v) * 257)
                .collect(),
        )
    } else {
        None
    };
    let mut rgba = Vec::with_capacity(n.checked_mul(4)?);
    for i in 0..n {
        rgba.extend_from_slice(&[
            (rgb[i * 3] >> 8) as u8,
            (rgb[i * 3 + 1] >> 8) as u8,
            (rgb[i * 3 + 2] >> 8) as u8,
            alpha.as_ref().map_or(255, |a| (a[i] >> 8) as u8),
        ]);
    }
    let mut converted = Document::from_rgba(name, doc.width, doc.height, &rgba);
    converted.image_resources = doc.image_resources.clone();
    if high {
        converted.depth = BitDepth::Sixteen;
        let mut flattened = Vec::with_capacity(n * (3 + usize::from(alpha.is_some())));
        let mut channels = Vec::new();
        for c in 0..3 {
            let values: Vec<u16> = (0..n).map(|i| rgb[i * 3 + c]).collect();
            flattened.extend_from_slice(&values);
            channels.push((c as i16, Samples::U16(values.into())));
        }
        if let Some(alpha) = alpha {
            flattened.extend_from_slice(&alpha);
            channels.push((-1, Samples::U16(alpha.into())));
            converted.composite.set_signed_merged_alpha(true);
        }
        converted
            .source
            .set_native(
                Some(BitDepth::Sixteen),
                Some(SourcePlanes {
                    depth: BitDepth::Sixteen,
                    width: doc.width,
                    height: doc.height,
                    samples: Samples::U16(flattened.into()),
                }),
            )
            .ok()?;
        let rect = PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        };
        converted.layers.last_mut()?.source_channels =
            Some(SourceChannels::new(BitDepth::Sixteen, rect, channels));
    }
    converted
        .source
        .set_working_profile(Some(pictura_codec::Profile::srgb().to_icc().into()));
    Some(converted)
}
