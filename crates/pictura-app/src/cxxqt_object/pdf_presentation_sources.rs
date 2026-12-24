//! PDF source preparation after a successful memory admission.

use std::io;

use cxx_qt::CxxQtType;
use pictura_core::{ColorMode, Document, PixelBuffer};

use super::super::helpers::automate_raster::{decode_oriented_with_profile, OrientedRaster};
use super::super::qobject::PictureView;

pub(super) fn describe_open(view: &PictureView) -> io::Result<(u32, u32, u64)> {
    let rust = view.rust();
    if rust.session.compatibility.access.is_read_only() {
        return Err(io::Error::new(
            io::ErrorKind::Unsupported,
            "read-only PDF presentation source is not supported",
        ));
    }
    let source = rust
        .session
        .doc
        .as_ref()
        .ok_or_else(|| io::Error::other("open PDF source is no longer available"))?;
    let pixels = super::limits::open_document(source).map_err(io::Error::other)?;
    let bytes = super::limits::page_bytes(pixels).map_err(io::Error::other)?;
    Ok((source.width, source.height, bytes))
}

/// The caller must admit the source snapshot and its later composite before
/// calling this on the GUI thread. The source view is never modified.
pub(super) fn snapshot_open_after_admission(view: &PictureView) -> io::Result<Document> {
    let rust = view.rust();
    if rust.session.compatibility.access.is_read_only() {
        return Err(io::Error::new(
            io::ErrorKind::Unsupported,
            "read-only PDF presentation source is not supported",
        ));
    }
    let source = rust
        .session
        .doc
        .as_ref()
        .ok_or_else(|| io::Error::other("open PDF source is no longer available"))?;
    minimal_snapshot(source)
}

/// Decode the same capped and probed bytes under the current color policy.
/// The caller holds the input and page reservations throughout this operation.
pub(super) fn decode_bytes_after_admission(
    bytes: &[u8],
    extension: &str,
    policy: pictura_codec::Policy,
) -> io::Result<Document> {
    let OrientedRaster {
        mut rgba,
        width,
        height,
        icc,
        exif,
    } = decode_oriented_with_profile(bytes, extension).map_err(io::Error::other)?;
    drop(exif);
    if icc
        .as_ref()
        .is_some_and(|profile| profile.len() > super::limits::MAX_PROFILE_BYTES)
    {
        return Err(io::Error::other("PDF source color profile exceeds 1 MiB"));
    }
    let profile = icc
        .as_ref()
        .map(|icc| pictura_codec::Profile::from_icc(icc))
        .transpose()
        .map_err(io::Error::other)?;
    let gray = profile
        .as_ref()
        .is_some_and(|profile| profile.channels() == Some(1));
    let pixels = rgba.as_chunks::<4>().0;
    if gray
        && pixels
            .iter()
            .any(|pixel| pixel[0] != pixel[1] || pixel[0] != pixel[2])
    {
        return Err(io::Error::other(
            "grayscale PDF source profile does not match RGB pixels",
        ));
    }
    if gray && policy == pictura_codec::Policy::Convert {
        let samples: Vec<u8> = pixels.iter().map(|pixel| pixel[0]).collect();
        let rgb = pictura_color::convert_space(
            profile.as_ref().expect("gray profile"),
            &pictura_codec::Profile::srgb(),
            &samples,
            pictura_color::Intent::RelativeColorimetric,
            false,
        )
        .map_err(io::Error::other)?;
        for (pixel, color) in rgba
            .as_chunks_mut::<4>()
            .0
            .iter_mut()
            .zip(rgb.as_chunks::<3>().0)
        {
            pixel[..3].copy_from_slice(color);
        }
    }
    let mut document = if gray && policy == pictura_codec::Policy::Preserve {
        let mut document = Document::new(
            width,
            height,
            ColorMode::Grayscale,
            pictura_core::BitDepth::Eight,
        );
        if pictura_render::add_raster_layer_from_rgba(
            &mut document,
            "PDF source",
            width,
            height,
            &rgba,
        )
        .is_empty()
        {
            return Err(io::Error::other("could not create grayscale PDF source"));
        }
        document
    } else {
        Document::from_rgba("PDF source", width, height, &rgba)
    };
    if let (Some(icc), Some(profile)) = (icc, profile) {
        if !profile.is_srgb() {
            match policy {
                pictura_codec::Policy::Preserve => {
                    document.source.set_working_profile(Some(icc.into()))
                }
                pictura_codec::Policy::Convert => {
                    if !gray {
                        document
                            .source
                            .set_working_profile(Some(icc.clone().into()));
                        if !pictura_codec::convert_document_with(
                            &mut document,
                            &pictura_codec::Profile::srgb(),
                            pictura_codec::ConversionOptions::default(),
                        ) {
                            return Err(io::Error::other(
                                "could not convert PDF source color profile",
                            ));
                        }
                    }
                    document.source.set_original_profile(Some(icc.into()));
                }
                pictura_codec::Policy::Off => {}
            }
        }
    }
    super::super::open_jobs::finalize_import(&mut document, &rgba);
    if let Some(resources) = pictura_codec::raster_image_resources(bytes) {
        let mut metadata = Document::new(0, 0, ColorMode::Rgb, pictura_core::BitDepth::Eight);
        metadata.image_resources = resources.into();
        if let Some(resolution) = pictura_codec::document_resolution(&metadata) {
            pictura_codec::set_document_resolution(&mut document, resolution);
        }
    }
    super::limits::open_document(&document).map_err(io::Error::other)?;
    Ok(document)
}

#[cfg(test)]
fn load_file_after_admission(path: &str, policy: pictura_codec::Policy) -> io::Result<Document> {
    let path = std::path::Path::new(path);
    let extension = path
        .extension()
        .and_then(|part| part.to_str())
        .unwrap_or_default();
    let bytes = super::super::helpers::automate_raster::read(path).map_err(io::Error::other)?;
    decode_bytes_after_admission(&bytes, extension, policy)
}

/// Render only the admitted working pixels and copy bounded presentation metadata.
pub(super) fn minimal_snapshot(source: &Document) -> io::Result<Document> {
    super::limits::open_document(source).map_err(io::Error::other)?;
    let buffer = composite_buffer(source)?;
    let mut document = Document::new(source.width, source.height, source.mode, source.depth);
    document
        .source
        .set_working_profile(source.source.working_profile().clone());
    if let Some(resolution) = pictura_codec::document_resolution(source) {
        pictura_codec::set_document_resolution(&mut document, resolution);
    }
    document
        .composite
        .replace(buffer)
        .map_err(|error| io::Error::other(format!("invalid PDF source composite: {error:?}")))?;
    document.composite.set_merged_output(true);
    Ok(document)
}

/// Render a snapshot without mutating its source view.
pub(super) fn composite_after_admission(mut document: Document) -> io::Result<Document> {
    let buffer = composite_buffer(&document)?;
    document
        .composite
        .replace(buffer)
        .map_err(|error| io::Error::other(format!("invalid PDF source composite: {error:?}")))?;
    document.composite.set_merged_output(true);
    Ok(document)
}

fn composite_buffer(document: &Document) -> io::Result<PixelBuffer> {
    let mut buffer = super::super::helpers_composite::current_buffer(document, false);
    if document.mode == ColorMode::Grayscale && buffer.channels >= 3 {
        if buffer.channels > 4 {
            return Err(io::Error::other("unsupported grayscale composite channels"));
        }
        let plane = buffer.pixel_count();
        let channels = if buffer.channels == 4 { 2 } else { 1 };
        let size = plane
            .checked_mul(channels)
            .ok_or_else(|| io::Error::other("grayscale composite size overflow"))?;
        let mut data = Vec::new();
        data.try_reserve_exact(size)
            .map_err(|error| io::Error::other(error.to_string()))?;
        data.extend_from_slice(&buffer.data[..plane]);
        if channels == 2 {
            data.extend_from_slice(&buffer.data[3 * plane..4 * plane]);
        }
        buffer = PixelBuffer {
            width: buffer.width,
            height: buffer.height,
            channels: channels as u8,
            data: data.into(),
        };
    }
    Ok(buffer)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn compositing_snapshot_preserves_source() {
        let source = Document::from_rgba("sample", 1, 1, &[10, 20, 30, 255]);
        let before = source.composite.buffer().data.clone();
        let snapshot = composite_after_admission(source.clone()).unwrap();
        assert_eq!(source.composite.buffer().data, before);
        assert_eq!(snapshot.composite.buffer().data, before);
    }
    #[test]
    fn grayscale_layers_keep_actual_alpha_in_pdf() {
        let mut source = Document::new(
            2,
            1,
            pictura_core::ColorMode::Grayscale,
            pictura_core::BitDepth::Eight,
        );
        assert!(!pictura_render::add_raster_layer_from_rgba(
            &mut source,
            "gray",
            2,
            1,
            &[80, 80, 80, 255, 160, 160, 160, 0]
        )
        .is_empty());
        let doc = composite_after_admission(source).unwrap();
        let buffer = doc.composite.buffer();
        assert_eq!(buffer.channels, 2);
        assert_eq!(buffer.data[2], 255);
        assert_eq!(buffer.data[3], 0);
        let Ok(gs) = pictura_codec::Ghostscript::locate() else {
            return;
        };
        let env = pictura_codec::pdf::PdfEnv {
            jpeg: &|_| None,
            now: 0,
            entropy: [0; 32],
            title: String::new(),
            live_text: None,
            proof: None,
            editing_doc: None,
        };
        let options = pictura_codec::pdf::PdfOptions {
            icc_profile: false,
            ..Default::default()
        };
        let mut writer = pictura_codec::pdf::PdfPagesStream::new(Vec::new(), &options).unwrap();
        writer.append(&doc, buffer, &env).unwrap();
        let path =
            std::env::temp_dir().join(format!("pictura-pdf-gray-{}.pdf", std::process::id()));
        std::fs::write(&path, writer.finish().unwrap()).unwrap();
        let pages = pictura_codec::pdf::import::page_info(&gs, &path, None).unwrap();
        let rendered = pictura_codec::pdf::import::render_page(
            &gs,
            &path,
            None,
            1,
            &pages[0],
            pictura_codec::pdf::import::CropTo::MediaBox,
            (2, 1),
            false,
        )
        .unwrap();
        std::fs::remove_file(path).unwrap();
        assert!(rendered.raster.rgba[0].abs_diff(80) <= 5);
        assert_eq!(rendered.raster.rgba[3], 255);
        assert_eq!(rendered.raster.rgba[7], 0);
    }

    #[test]
    fn pdf_source_orientation_and_policy() {
        let rgb = [200, 50, 100, 25, 100, 220];
        let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&rgb, 2, 1, 3, 100);
        assert!(!jpeg.is_empty());
        let icc = pictura_codec::Profile::adobe_rgb().to_icc();
        let bytes = pictura_codec::embed_raster_metadata(
            &jpeg,
            "jpg",
            &pictura_codec::RasterMetadata {
                icc: Some(icc.clone()),
                exif: Some(b"II\x2a\0\x08\0\0\0\x01\0\x12\x01\x03\0\x01\0\0\0\x06\0\0\0".to_vec()),
                ..Default::default()
            },
        )
        .unwrap();
        let path =
            std::env::temp_dir().join(format!("pictura-pdf-policy-{}.jpg", std::process::id()));
        std::fs::write(&path, bytes).unwrap();
        let load = |policy| load_file_after_admission(path.to_str().unwrap(), policy).unwrap();
        let preserve = load(pictura_codec::Policy::Preserve);
        let convert = load(pictura_codec::Policy::Convert);
        let off = load(pictura_codec::Policy::Off);
        std::fs::remove_file(path).unwrap();
        assert_eq!((preserve.width, preserve.height), (1, 2));
        assert_eq!((convert.width, convert.height), (1, 2));
        assert_eq!((off.width, off.height), (1, 2));
        assert_eq!(
            preserve.source.working_profile().as_deref(),
            Some(icc.as_slice())
        );
        assert_eq!(
            convert.source.original_profile().as_deref(),
            Some(icc.as_slice())
        );
        assert!(off.source.working_profile().is_none());
        assert!(off.source.original_profile().is_none());
        assert_ne!(convert.composite.buffer().data, off.composite.buffer().data);
    }

    #[test]
    fn minimal_snapshot_excludes_unrelated_metadata_and_layers() {
        let mut source = Document::from_rgba("sample", 1, 1, &[10, 20, 30, 255]);
        source.image_resources = vec![7; 128 * 1024].into();
        let snapshot = minimal_snapshot(&source).unwrap();
        assert!(snapshot.layers.is_empty());
        assert!(snapshot.image_resources.len() < 1024);
        assert_eq!(
            snapshot.composite.buffer().data,
            source.composite.buffer().data
        );
        source
            .source
            .set_working_profile(Some(vec![0; 1024 * 1024 + 1].into()));
        assert!(minimal_snapshot(&source).is_err());
        source.source.set_working_profile(None);
        source.image_resources = vec![0; 1024 * 1024 + 1].into();
        assert!(minimal_snapshot(&source).is_err());
    }

    #[test]
    fn oversized_embedded_profile_is_refused() {
        let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[120, 80, 40], 1, 1, 3, 100);
        let mut icc = pictura_codec::Profile::adobe_rgb().to_icc();
        icc.resize(super::super::limits::MAX_PROFILE_BYTES + 1, 0);
        let len = (icc.len() as u32).to_be_bytes();
        icc[..4].copy_from_slice(&len);
        assert!(pictura_codec::Profile::from_icc(&icc).is_ok());
        let bytes = pictura_codec::embed_raster_metadata(
            &jpeg,
            "jpg",
            &pictura_codec::RasterMetadata {
                icc: Some(icc),
                ..Default::default()
            },
        )
        .unwrap();
        let error = decode_bytes_after_admission(&bytes, "jpg", pictura_codec::Policy::Preserve)
            .unwrap_err();
        assert!(error.to_string().contains("1 MiB"));
    }

    fn jpeg_segment(marker: u8, payload: &[u8]) -> Vec<u8> {
        let mut bytes = vec![0xff, marker];
        bytes.extend_from_slice(&((payload.len() + 2) as u16).to_be_bytes());
        bytes.extend_from_slice(payload);
        bytes
    }

    #[test]
    fn reordered_jpeg_icc_is_honored() {
        let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[120, 80, 40], 1, 1, 3, 100);
        let icc = pictura_codec::Profile::adobe_rgb().to_icc();
        let split = icc.len() / 2;
        let mut bytes = jpeg[..2].to_vec();
        for (sequence, data) in [(2, &icc[split..]), (1, &icc[..split])] {
            let mut payload = b"ICC_PROFILE\0".to_vec();
            payload.extend([sequence, 2]);
            payload.extend_from_slice(data);
            bytes.extend(jpeg_segment(0xe2, &payload));
        }
        bytes.extend_from_slice(&jpeg[2..]);
        let doc =
            decode_bytes_after_admission(&bytes, "jpg", pictura_codec::Policy::Preserve).unwrap();
        assert_eq!(
            doc.source.working_profile().as_deref(),
            Some(icc.as_slice())
        );
    }

    #[test]
    fn large_unrelated_jpeg_resources_are_discarded() {
        let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[120, 80, 40], 1, 1, 3, 100);
        let mut metadata = Document::new(
            1,
            1,
            pictura_core::ColorMode::Rgb,
            pictura_core::BitDepth::Eight,
        );
        pictura_codec::set_document_resolution(
            &mut metadata,
            pictura_codec::Resolution {
                ppi: 144.0,
                per_cm: false,
            },
        );
        let mut resources = metadata.image_resources.to_vec();
        let unrelated = pictura_codec::frame_image_resource(1060, "", &vec![7; 1024 * 1024 + 1]);
        resources.extend(pictura_codec::encode_image_resources(&[unrelated]));
        let mut bytes = jpeg[..2].to_vec();
        for chunk in resources.chunks(60_000) {
            let mut payload = b"Photoshop 3.0\0".to_vec();
            payload.extend_from_slice(chunk);
            bytes.extend(jpeg_segment(0xed, &payload));
        }
        bytes.extend_from_slice(&jpeg[2..]);
        let doc =
            decode_bytes_after_admission(&bytes, "jpg", pictura_codec::Policy::Preserve).unwrap();
        assert!(doc.image_resources.len() < 1024);
        assert_eq!(pictura_codec::document_resolution(&doc).unwrap().ppi, 144.0);
    }

    #[test]
    fn grayscale_tagged_jpeg_obeys_color_policy() {
        let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[80, 160], 2, 1, 1, 100);
        assert!(!jpeg.is_empty());
        let icc = pictura_codec::Profile::gray_gamma22().to_icc();
        let bytes = pictura_codec::embed_raster_metadata(
            &jpeg,
            "jpg",
            &pictura_codec::RasterMetadata {
                icc: Some(icc.clone()),
                ..Default::default()
            },
        )
        .unwrap();
        let preserve =
            decode_bytes_after_admission(&bytes, "jpg", pictura_codec::Policy::Preserve).unwrap();
        let convert =
            decode_bytes_after_admission(&bytes, "jpg", pictura_codec::Policy::Convert).unwrap();
        let off = decode_bytes_after_admission(&bytes, "jpg", pictura_codec::Policy::Off).unwrap();
        assert_eq!(preserve.mode, ColorMode::Grayscale);
        assert_eq!(
            preserve.source.working_profile().as_deref(),
            Some(icc.as_slice())
        );
        assert_eq!(convert.mode, ColorMode::Rgb);
        assert_eq!(
            convert.source.original_profile().as_deref(),
            Some(icc.as_slice())
        );
        assert!(off.source.working_profile().is_none());
        assert!(off.source.original_profile().is_none());
        let rendered = composite_after_admission(preserve).unwrap();
        assert_eq!(rendered.composite.buffer().channels, 2);
    }
}
