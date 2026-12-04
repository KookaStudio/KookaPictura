use pictura_core::Document;

use super::{
    decode_image_resources_with_len, encode_image_resources, frame_image_resource,
    image_resource_data,
};

const PIXEL_ASPECT_RATIO: u16 = 1064;

/// The width-to-height ratio of a document pixel. Missing and malformed
/// resources represent square pixels.
pub fn document_pixel_aspect_ratio(document: &Document) -> f64 {
    image_resource_data(&document.image_resources, PIXEL_ASPECT_RATIO)
        .and_then(decode_ratio)
        .unwrap_or(1.0)
}

fn decode_ratio(data: &[u8]) -> Option<f64> {
    let version = u32::from_be_bytes(data.get(..4)?.try_into().ok()?);
    let ratio = f64::from_be_bytes(data.get(4..12)?.try_into().ok()?);
    (matches!(version, 1 | 2) && ratio.is_finite() && ratio > 0.0).then_some(ratio)
}

/// Write native resource 1064. Return whether the document metadata changed.
pub fn set_document_pixel_aspect_ratio(document: &mut Document, ratio: f64) -> bool {
    if !ratio.is_finite() || ratio <= 0.0 || document_pixel_aspect_ratio(document) == ratio {
        return false;
    }
    let (mut resources, consumed) = decode_image_resources_with_len(document);
    let position = resources
        .iter()
        .position(|resource| resource.id == PIXEL_ASPECT_RATIO)
        .unwrap_or(resources.len());
    resources.retain(|resource| resource.id != PIXEL_ASPECT_RATIO);
    let mut data = [0; 12];
    data[..4].copy_from_slice(&2u32.to_be_bytes());
    data[4..].copy_from_slice(&ratio.to_be_bytes());
    resources.insert(
        position,
        frame_image_resource(PIXEL_ASPECT_RATIO, "", &data),
    );
    let mut section = encode_image_resources(&resources);
    section.extend_from_slice(&document.image_resources[consumed..]);
    document.image_resources = section.into();
    true
}
