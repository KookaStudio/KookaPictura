use pictura_codec::{ChannelDisplayInfo, DuotoneSpec, InkColor, SPOT_CHANNEL_MODE};
use pictura_core::{
    BitDepth, Channel, ColorMode, Document, LayerStack, PixelBuffer, Plane, Samples, SourcePlanes,
};
use pictura_ops::OpsError;

use super::{multichannel, planes};

pub fn can_edit_duotone(doc: &Document) -> bool {
    if area(doc).is_none() || !doc.variables.protected_ids().is_empty() {
        return false;
    }
    match doc.document_color_mode() {
        ColorMode::Grayscale => {
            doc.mode == ColorMode::Grayscale
                && doc.depth == BitDepth::Eight
                && doc.document_bit_depth() == BitDepth::Eight
                && doc.channels.len() < pictura_core::channels::MAX_CHANNELS as usize
        }
        ColorMode::Duotone => duotone_document_options(doc).is_some(),
        _ => false,
    }
}

pub fn duotone_document_options(doc: &Document) -> Option<DuotoneSpec> {
    let area = area(doc)?;
    let source = doc.source.planes().as_ref()?;
    if doc.source.mode() != Some(ColorMode::Duotone)
        || doc.document_bit_depth() != BitDepth::Eight
        || !doc.layers.is_empty()
        || !doc.has_stored_composite()
        || !doc.composite.merged_output()
        || doc.composite.channels != 3
        || source.width != doc.width
        || source.height != doc.height
        || source.depth != BitDepth::Eight
        || !matches!(&source.samples, Samples::U8(gray) if gray.len() >= area)
    {
        return None;
    }
    pictura_codec::decode_ado(&doc.color_mode_data)
}

pub fn convert_to_duotone(doc: &mut Document, spec: &DuotoneSpec) -> Result<bool, OpsError> {
    let encoded = pictura_codec::encode_ado(spec)
        .ok_or_else(|| OpsError::InvalidParams("invalid Duotone options".into()))?;
    if !can_edit_duotone(doc) {
        return Err(unavailable());
    }
    let pixels = area(doc).ok_or_else(unavailable)?;
    if doc
        .channels
        .iter()
        .any(|channel| channel.data.len() != pixels)
    {
        return Err(OpsError::InvalidParams(
            "invalid Duotone extra channel length".into(),
        ));
    }
    let current = duotone_document_options(doc);
    let cost = if doc.layers.is_empty() { 8 } else { 40 };
    let _admission = reserve(doc, cost)?;
    let gray = if let Some(current) = &current {
        let gray = matching_gray(doc, current)?;
        if current == spec {
            return Ok(false);
        }
        gray
    } else {
        flatten_gray(doc)?
    };
    let preview = pictura_codec::duotone_preview(doc.width, doc.height, &gray, spec)
        .ok_or_else(unavailable)?;
    doc.layers = LayerStack::default();
    doc.mode = ColorMode::Rgb;
    doc.depth = BitDepth::Eight;
    doc.source
        .set_encoding(Some(ColorMode::Duotone), None)
        .expect("valid Duotone source encoding");
    doc.source
        .set_native(
            None,
            Some(SourcePlanes {
                depth: BitDepth::Eight,
                width: doc.width,
                height: doc.height,
                samples: Samples::U8(gray),
            }),
        )
        .expect("valid Duotone source");
    if current.is_none() {
        doc.source.set_working_profile(None);
        doc.source.set_original_profile(None);
        pictura_codec::strip_document_icc(doc);
    }
    doc.color_mode_data = encoded.to_vec().into();
    doc.composite
        .replace(preview)
        .expect("valid Duotone preview");
    doc.composite.set_merged_output(true);
    doc.composite.set_signed_merged_alpha(false);
    Ok(true)
}

pub(super) fn split_plates(doc: &mut Document) -> Result<(), OpsError> {
    let spec = duotone_document_options(doc).ok_or_else(unavailable)?;
    let pixels = area(doc).ok_or_else(unavailable)?;
    let count = spec.inks.len();
    if count + doc.channels.len() > pictura_core::channels::MAX_CHANNELS as usize
        || !doc.variables.protected_ids().is_empty()
        || doc
            .channels
            .iter()
            .any(|channel| channel.data.len() != pixels)
    {
        return Err(unavailable());
    }
    let _admission = reserve(doc, count as u64 + 9)?;
    let gray = matching_gray(doc, &spec)?;
    let mut plates = Vec::with_capacity(count + doc.channels.len());
    let mut names = Vec::with_capacity(plates.capacity());
    let mut display = Vec::with_capacity(plates.capacity());
    for ink in &spec.inks {
        let lut = pictura_codec::duotone_spot_lut(ink);
        plates.push(Channel {
            id: 0,
            data: map_plate(doc, &gray, |sample| lut[usize::from(sample)]),
        });
        names.push(ink.name.clone());
        let rgb = ink.color.preview_rgb().ok_or_else(unavailable)?;
        display.push(ChannelDisplayInfo {
            color_space: 0,
            components: InkColor::from_rgb(rgb).components,
            opacity: 100,
            mode: SPOT_CHANNEL_MODE,
        });
    }
    let mut staged = doc.clone();
    pictura_codec::prepend_alpha_identifiers(&mut staged, count);
    multichannel::append_existing_plates(&mut staged, &mut plates, &mut names, &mut display);
    multichannel::install_plates(&mut staged, plates, &names, &display, None);
    *doc = staged;
    Ok(())
}

pub(super) fn restore_grayscale(doc: &mut Document, spec: &DuotoneSpec) -> Result<(), OpsError> {
    let _admission = reserve(doc, 8)?;
    let gray = matching_gray(doc, spec)?;
    doc.mode = ColorMode::Grayscale;
    doc.composite
        .replace(PixelBuffer {
            width: doc.width,
            height: doc.height,
            channels: 1,
            data: gray,
        })
        .expect("valid Duotone gray plate");
    planes::drop_source_state(doc);
    pictura_codec::strip_document_icc(doc);
    planes::background_from_composite(doc);
    Ok(())
}

fn unavailable() -> OpsError {
    OpsError::Unsupported("Duotone needs 8-bit Grayscale or supported flat Duotone settings".into())
}

fn area(doc: &Document) -> Option<usize> {
    let pixels = (doc.width as usize).checked_mul(doc.height as usize)?;
    if pixels == 0 || doc.width > i32::MAX as u32 || doc.height > i32::MAX as u32 {
        return None;
    }
    pixels.checked_mul(4).map(|_| pixels)
}

fn reserve(
    doc: &Document,
    per_pixel: u64,
) -> Result<pictura_core::memory::Reservation<'static>, OpsError> {
    let bytes = u64::from(doc.width)
        .checked_mul(u64::from(doc.height))
        .and_then(|pixels| pixels.checked_mul(per_pixel))
        .ok_or_else(unavailable)?;
    Ok(pictura_core::memory::governor().reserve(bytes, "Duotone conversion")?)
}

fn matching_gray(doc: &Document, spec: &DuotoneSpec) -> Result<Plane<u8>, OpsError> {
    let pixels = area(doc).ok_or_else(unavailable)?;
    let store = doc.source.planes().as_ref().ok_or_else(unavailable)?;
    let Samples::U8(samples) = &store.samples else {
        return Err(unavailable());
    };
    let gray = if samples.len() == pixels {
        samples.clone()
    } else if samples.len() > pixels {
        map_plate(doc, samples, |sample| sample)
    } else {
        return Err(unavailable());
    };
    if !pictura_codec::matches_duotone_preview(
        doc.width,
        doc.height,
        &gray,
        &doc.composite.data,
        Some(spec),
    ) {
        return Err(OpsError::Unsupported(
            "Duotone pixels have changed outside its Options".into(),
        ));
    }
    Ok(gray)
}

fn flatten_gray(doc: &Document) -> Result<Plane<u8>, OpsError> {
    let pixels = area(doc).ok_or_else(unavailable)?;
    if !doc.layers.is_empty() {
        let mut scratch = doc.clone();
        crate::flatten(&mut scratch)
            .map_err(|error| OpsError::InvalidParams(format!("{error:?}")))?;
        return scratch.layers[0]
            .channels()
            .iter()
            .find(|channel| channel.id == 0 && channel.data.len() == pixels)
            .map(|channel| channel.data.clone())
            .ok_or_else(unavailable);
    }
    let composite = &doc.composite;
    let channels = usize::from(composite.channels);
    if !doc.has_stored_composite()
        || !matches!(channels, 1 | 3 | 4)
        || composite.data.len() != pixels * channels
    {
        return Err(unavailable());
    }
    if channels == 1 {
        return Ok(composite.data.clone());
    }
    if channels == 3 {
        return Ok(map_plate(doc, &composite.data, |sample| sample));
    }

    let (w, h) = (doc.width as usize, doc.height as usize);
    let mut value = vec![0; w];
    let mut alpha = vec![0; w];
    let mut gray = Plane::filled(w, h, 1, 255);
    for y in 0..h {
        composite.data.read_into(y * w, &mut value);
        composite.data.read_into(3 * pixels + y * w, &mut alpha);
        for (sample, &opacity) in value.iter_mut().zip(&alpha) {
            let ink = u16::from(255 - *sample) * u16::from(opacity);
            *sample = 255 - ((ink + 127) / 255) as u8;
        }
        gray.write_rect_from(0..w, y..y + 1, w, &value);
    }
    gray.settle();
    Ok(gray)
}

fn map_plate(doc: &Document, source: &Plane<u8>, map: impl Fn(u8) -> u8) -> Plane<u8> {
    let (w, h) = (doc.width as usize, doc.height as usize);
    let mut mapped = Plane::filled(w, h, 1, 255);
    let mut row = vec![0; w];
    for y in 0..h {
        source.read_into(y * w, &mut row);
        for value in &mut row {
            *value = map(*value);
        }
        mapped.write_rect_from(0..w, y..y + 1, w, &row);
    }
    mapped.settle();
    mapped
}

#[cfg(test)]
#[path = "duotone_tests.rs"]
mod tests;
