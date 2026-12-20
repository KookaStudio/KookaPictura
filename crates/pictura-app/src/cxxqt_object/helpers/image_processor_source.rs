//! Capped ordinary JPEG source preparation for Image Processor.

use pictura_core::{memory::Reservation, Document};
use std::path::Path;

#[allow(dead_code)]
pub(in crate::cxxqt_object) struct JpegSource {
    pub document: Document,
    _input: Reservation<'static>,
    _working: Reservation<'static>,
}

#[allow(dead_code)]
pub(in crate::cxxqt_object) fn decode_jpeg_source(path: &Path) -> Result<JpegSource, &'static str> {
    let input = pictura_core::memory::governor()
        .reserve(
            super::automate_raster::MAX_FILE_BYTES,
            "an Image Processor input",
        )
        .map_err(|_| "Not enough memory to read the input.")?;
    let bytes = super::automate_raster::read(path)?;
    let extension = path
        .extension()
        .and_then(|value| value.to_str())
        .unwrap_or_default();
    if !["jpg", "jpeg", "jpe"]
        .iter()
        .any(|name| extension.eq_ignore_ascii_case(name))
    {
        return Err("The input is not a JPEG.");
    }
    let expected = super::automate_raster::probe(&bytes, extension)?;
    if !jpeg_is_rgb8(&bytes) {
        return Err("Only 8-bit three-component JPEG input is supported.");
    }
    let estimate = u64::from(expected.0)
        .checked_mul(u64::from(expected.1))
        .and_then(|pixels| pixels.checked_mul(48))
        .and_then(|bytes| bytes.checked_add(64 * 1024 * 1024))
        .ok_or("JPEG memory estimate overflow.")?;
    let working = pictura_core::memory::governor()
        .reserve(estimate, "an Image Processor source")
        .map_err(|_| "Not enough memory to decode the input.")?;
    let super::automate_raster::OrientedRaster {
        rgba,
        width,
        height,
        icc,
        exif,
    } = super::automate_raster::decode_oriented_with_profile(&bytes, extension)
        .map_err(|_| "Could not decode JPEG or its metadata.")?;
    let name = path
        .file_stem()
        .and_then(|name| name.to_str())
        .unwrap_or("Image");
    let mut document = Document::from_rgba(name, width, height, &rgba);
    super::super::open_jobs::finalize_import(&mut document, &rgba);
    if let Some(resources) = pictura_codec::raster_image_resources(&bytes) {
        document.image_resources = resources.into();
    }
    // Replace the source EXIF with the orientation-normalized copy.
    let original = pictura_codec::decode_image_resources(&document);
    if pictura_codec::encode_image_resources(&original).as_slice() != &document.image_resources[..]
    {
        return Err("Could not safely remove stale EXIF orientation.");
    }
    let mut resources = original
        .into_iter()
        .filter(|item| {
            item.id != pictura_codec::EXIF_DATA_1 && item.id != pictura_codec::EXIF_DATA_3
        })
        .collect::<Vec<_>>();
    if let Some(exif) = exif {
        resources.push(pictura_codec::frame_image_resource(
            pictura_codec::EXIF_DATA_1,
            "",
            &exif,
        ));
    }
    document.image_resources = pictura_codec::encode_image_resources(&resources).into();
    if let Some(icc) = icc {
        if pictura_codec::Profile::from_icc(&icc)
            .ok()
            .and_then(|profile| profile.channels())
            != Some(3)
        {
            return Err("The JPEG profile is not RGB.");
        }
        pictura_codec::embed_document_icc(&mut document, &icc);
    }
    Ok(JpegSource {
        document,
        _input: input,
        _working: working,
    })
}

#[allow(dead_code)]
pub(in crate::cxxqt_object) struct PsdSource {
    pub document: Document,
    _input: Reservation<'static>,
    _working: Reservation<'static>,
}

/// A bounded non-lazy PSD open. Retain the admissions until this source drops.
#[allow(dead_code)]
pub(in crate::cxxqt_object) fn decode_psd_source(path: &Path) -> Result<PsdSource, String> {
    const FILE_LIMIT: u64 = 32 * 1024 * 1024;
    const WORKING: u64 = 320 * 1024 * 1024;
    let input = pictura_core::memory::governor()
        .reserve(FILE_LIMIT, "an Image Processor PSD input")
        .map_err(|error| error.to_string())?;
    let bytes =
        super::safe_io::read_regular_capped(path, FILE_LIMIT).map_err(|error| error.to_string())?;
    let working = pictura_core::memory::governor()
        .reserve(WORKING, "an Image Processor PSD decode")
        .map_err(|error| error.to_string())?;
    let budget = pictura_codec::ImageBudget {
        max_dimension: 8192,
        max_alloc_bytes: 64 * 1024 * 1024,
        max_document_bytes: 128 * 1024 * 1024,
        max_tiled_bytes: 128 * 1024 * 1024,
    };
    let document = pictura_codec::read_psd_within(&bytes, pictura_codec::Policy::Preserve, budget)
        .map_err(|error| error.to_string())?;
    let version = pictura_codec::document_version(&document);
    if super::super::open_jobs::compatibility::native_access(&document, &version).is_read_only() {
        return Err("The PSD contains unsupported document features.".into());
    }
    Ok(PsdSource {
        document,
        _input: input,
        _working: working,
    })
}

fn jpeg_is_rgb8(bytes: &[u8]) -> bool {
    if !bytes.starts_with(&[0xff, 0xd8]) {
        return false;
    }
    let mut pos = 2usize;
    while pos < bytes.len() {
        if bytes[pos] != 0xff {
            return false;
        }
        while bytes.get(pos) == Some(&0xff) {
            pos += 1;
        }
        let Some(&marker) = bytes.get(pos) else {
            return false;
        };
        pos += 1;
        if marker == 0xd9 || marker == 0xda || marker == 0 {
            return false;
        }
        if marker == 0x01 || (0xd0..=0xd8).contains(&marker) {
            continue;
        }
        let Some(header) = bytes.get(pos..pos.saturating_add(2)) else {
            return false;
        };
        let length = usize::from(u16::from_be_bytes([header[0], header[1]]));
        if length < 2 {
            return false;
        }
        let Some(end) = pos.checked_add(length).filter(|end| *end <= bytes.len()) else {
            return false;
        };
        if (0xc0..=0xcf).contains(&marker) && !matches!(marker, 0xc4 | 0xc8 | 0xcc) {
            let Some(frame) = bytes.get(pos + 2..end) else {
                return false;
            };
            return frame.len() >= 15 && frame[0] == 8 && frame[5] == 3;
        }
        pos = end;
    }
    false
}

#[cfg(test)]
#[path = "image_processor_source_tests.rs"]
mod tests;
