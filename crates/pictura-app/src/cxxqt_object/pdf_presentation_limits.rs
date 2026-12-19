//! Practical limits for a single PDF presentation page.

use pictura_core::{BitDepth, BlendMode, ColorMode, Document, Knockout, LayerKind};

const MAX_SIDE: u32 = 8192;
const MAX_PIXELS: u64 = 16_000_000;
pub(super) const MAX_PROFILE_BYTES: usize = 1024 * 1024;

pub(super) fn dimensions(width: u32, height: u32) -> Result<u64, &'static str> {
    let pixels = u64::from(width)
        .checked_mul(u64::from(height))
        .ok_or("PDF page size overflow")?;
    if width == 0 || height == 0 || width > MAX_SIDE || height > MAX_SIDE || pixels > MAX_PIXELS {
        return Err("PDF pages are limited to 8192 pixels per side and 16 million pixels");
    }
    Ok(pixels)
}

pub(super) fn page_bytes(pixels: u64) -> Result<u64, &'static str> {
    pixels
        .checked_mul(64)
        .and_then(|bytes| bytes.checked_add(128 * 1024 * 1024))
        .ok_or("PDF page memory estimate overflow")
}

pub(super) fn open_document(doc: &Document) -> Result<u64, &'static str> {
    let pixels = dimensions(doc.width, doc.height)?;
    if !matches!(
        doc.document_color_mode(),
        ColorMode::Rgb | ColorMode::Grayscale
    ) || !matches!(doc.mode, ColorMode::Rgb | ColorMode::Grayscale)
        || doc.document_bit_depth() != BitDepth::Eight
        || doc.depth != BitDepth::Eight
        || doc.image_resources.len() > MAX_PROFILE_BYTES
        || doc
            .source
            .working_profile()
            .as_ref()
            .is_some_and(|icc| icc.len() > MAX_PROFILE_BYTES)
        || doc.layers.len() > 1
    {
        return Err("PDF presentation supports only simple 8-bit RGB or grayscale documents with ICC profiles up to 1 MiB");
    }
    if let Some(layer) = doc.layers.first() {
        let rect = layer.rect;
        let width = i64::from(rect.right) - i64::from(rect.left);
        let height = i64::from(rect.bottom) - i64::from(rect.top);
        let area = width
            .checked_mul(height)
            .and_then(|area| usize::try_from(area).ok());
        if layer.kind() != LayerKind::Pixel
            || layer.blend != BlendMode::Normal
            || layer.mask.is_some()
            || layer.vector_mask.is_some()
            || layer.blend_if.is_some()
            || layer.source_channels.is_some()
            || layer.clipping
            || layer.knockout != Knockout::None
            || layer.blend_interior
            || !layer.restricted_channels.is_empty()
            || !layer.extra_blocks().is_empty()
            || layer.pixel_data_irrelevant
            || rect.left < 0
            || rect.top < 0
            || rect.right > doc.width as i32
            || rect.bottom > doc.height as i32
            || width <= 0
            || height <= 0
            || area.is_none_or(|area| {
                layer
                    .channels()
                    .iter()
                    .any(|channel| channel.data.len() != area)
            })
        {
            return Err("PDF presentation cannot render this complex layer");
        }
    }
    Ok(pixels)
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{BitDepth, ColorMode, Document, LayerContent};

    #[test]
    fn dimensions_and_estimate_are_checked() {
        assert!(dimensions(1, 1).is_ok());
        assert!(dimensions(8192, 1).is_ok());
        assert!(dimensions(8193, 1).is_err());
        assert!(dimensions(4000, 4000).is_ok());
        assert!(dimensions(4001, 4000).is_err());
        assert!(dimensions(0, 1).is_err());
        assert!(page_bytes(u64::MAX).is_err());
        assert_eq!(page_bytes(1).unwrap(), 128 * 1024 * 1024 + 64);
    }

    #[test]
    fn only_plain_8_bit_open_documents_are_accepted() {
        let plain = Document::from_rgba("sample", 1, 1, &[10, 20, 30, 255]);
        assert!(open_document(&plain).is_ok());
        let mut layered = plain.clone();
        layered
            .layers
            .push(pictura_core::Layer::new(LayerContent::Pixel))
            .unwrap();
        assert!(open_document(&layered).is_err());
        let mut masked = plain.clone();
        masked.layers[0].blend = pictura_core::BlendMode::Multiply;
        assert!(open_document(&masked).is_err());
        let deep = Document::new(1, 1, ColorMode::Rgb, BitDepth::Sixteen);
        assert!(open_document(&deep).is_err());
    }
}
