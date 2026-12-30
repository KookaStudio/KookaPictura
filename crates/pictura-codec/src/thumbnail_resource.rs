//! The PSD thumbnail: image resource 1036, a 28-byte header and a JFIF image.
//! Resource 1033 is the BGR form Photoshop 4 wrote; it is never written, and it
//! goes when the thumbnail is replaced or removed.

use pictura_core::Document;

use crate::image_resources::{decode_section, encode_image_resources, frame_image_resource};
use crate::PsdError;

const THUMBNAIL: u16 = 1036;
const THUMBNAIL_BGR: u16 = 1033;
/// The header's `kJpegRGB` format code.
const JPEG_RGB: u32 = 1;
const BITS_PER_PIXEL: u16 = 24;
const QUALITY: u8 = 85;

/// Whether the document's preserved resources hold a thumbnail.
pub fn has_thumbnail(doc: &Document) -> bool {
    let (resources, _) = decode_section(&doc.image_resources);
    resources
        .iter()
        .any(|resource| matches!(resource.id, THUMBNAIL | THUMBNAIL_BGR))
}

/// Replace the document's thumbnail with `width` x `height` packed RGB pixels.
/// Every other block and any unparsed trailing bytes are kept.
pub fn set_thumbnail(
    doc: &mut Document,
    width: u32,
    height: u32,
    rgb: &[u8],
) -> Result<(), PsdError> {
    let mut jpeg = Vec::new();
    image::codecs::jpeg::JpegEncoder::new_with_quality(&mut jpeg, QUALITY)
        .encode(rgb, width, height, image::ExtendedColorType::Rgb8)
        .map_err(|error| PsdError::Invalid(format!("thumbnail: {error}")))?;
    let row_bytes = (width * u32::from(BITS_PER_PIXEL)).div_ceil(32) * 4;
    let mut data = Vec::with_capacity(28 + jpeg.len());
    for value in [
        JPEG_RGB,
        width,
        height,
        row_bytes,
        row_bytes * height,
        jpeg.len() as u32,
    ] {
        data.extend_from_slice(&value.to_be_bytes());
    }
    data.extend_from_slice(&BITS_PER_PIXEL.to_be_bytes());
    data.extend_from_slice(&1u16.to_be_bytes());
    data.extend_from_slice(&jpeg);
    replace(doc, Some(&data));
    Ok(())
}

/// Remove the document's thumbnail, if it has one.
pub fn remove_thumbnail(doc: &mut Document) {
    if has_thumbnail(doc) {
        replace(doc, None);
    }
}

fn replace(doc: &mut Document, data: Option<&[u8]>) {
    let (mut resources, consumed) = decode_section(&doc.image_resources);
    resources.retain(|resource| !matches!(resource.id, THUMBNAIL | THUMBNAIL_BGR));
    if let Some(data) = data {
        resources.push(frame_image_resource(THUMBNAIL, "", data));
    }
    let mut section = encode_image_resources(&resources);
    section.extend_from_slice(&doc.image_resources[consumed..]);
    doc.image_resources = section.into();
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{BitDepth, ColorMode};

    // [pane_image_previews_current]
    #[test]
    fn a_thumbnail_replaces_the_stored_one() {
        let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight);
        let other = frame_image_resource(1060, "", b"xmp");
        let section = encode_image_resources(&[
            frame_image_resource(THUMBNAIL_BGR, "", b"old"),
            other.clone(),
            frame_image_resource(THUMBNAIL, "", b"stale"),
        ]);
        doc.image_resources = section.into();
        assert!(has_thumbnail(&doc));

        set_thumbnail(&mut doc, 3, 2, &[200; 18]).expect("encodes");
        let (resources, _) = decode_section(&doc.image_resources);
        assert_eq!(resources.len(), 2);
        assert_eq!(resources[0].raw, other.raw);
        let data = &resources[1].data;
        let word = |at: usize| u32::from_be_bytes(data[at..at + 4].try_into().unwrap());
        assert_eq!(
            [word(0), word(4), word(8), word(12), word(16)],
            [1, 3, 2, 12, 24]
        );
        assert_eq!(word(20) as usize, data.len() - 28);
        assert_eq!(data[24..28], [0, 24, 0, 1]);
        assert_eq!(data[28..30], [0xff, 0xd8], "a JPEG follows the header");

        remove_thumbnail(&mut doc);
        assert!(!has_thumbnail(&doc));
        assert_eq!(&doc.image_resources[..], other.raw.as_slice());
    }
}
