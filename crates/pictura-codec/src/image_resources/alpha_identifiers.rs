use pictura_core::Document;

use super::{
    decode_image_resources_with_len, encode_image_resources, frame_image_resource, ImageResource,
};

/// One big-endian identifier per extra channel, in channel order.
pub(crate) const ALPHA_IDENTIFIERS: u16 = 1053;

pub(crate) fn decode_alpha_identifiers(
    resources: &[ImageResource],
) -> impl Iterator<Item = u32> + '_ {
    resources
        .iter()
        .find(|resource| resource.id == ALPHA_IDENTIFIERS)
        .into_iter()
        .flat_map(|resource| resource.data.as_chunks::<4>().0.iter().copied())
        .map(u32::from_be_bytes)
}

/// Assign identifiers for new channels prepended to the current extra channels.
/// Call before changing the extra-channel list.
pub fn prepend_alpha_identifiers(document: &mut Document, count: usize) {
    let (mut resources, consumed) = decode_image_resources_with_len(document);
    let old_count = document.channels.len();
    let existing: Vec<_> = decode_alpha_identifiers(&resources)
        .take(old_count)
        .collect();
    let mut available = (1..).filter(|id| !existing.contains(id));
    // Give missing old entries first choice of the unused identifiers.
    let missing: Vec<_> = available
        .by_ref()
        .take(old_count - existing.len())
        .collect();
    let bytes: Vec<_> = available
        .take(count)
        .chain(existing.iter().copied())
        .chain(missing)
        .flat_map(u32::to_be_bytes)
        .collect();
    resources.retain(|resource| resource.id != ALPHA_IDENTIFIERS);
    resources.push(frame_image_resource(ALPHA_IDENTIFIERS, "", &bytes));
    let mut section = encode_image_resources(&resources);
    section.extend_from_slice(&document.image_resources[consumed..]);
    document.image_resources = section.into();
}
