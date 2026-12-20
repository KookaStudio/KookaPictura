//! Encode one Image Processor output and publish a unique destination.

use super::image_processor_prepare::{prepare_output, OutputFormat};
use crate::cxxqt_object::impl_core::save::save_composite;
use pictura_core::{ColorMode, Document};
use pictura_script::image_processor::model::{jpeg_quality, ImageProcessorSettings};
use std::io::{BufWriter, Write};
use std::path::{Path, PathBuf};

#[cfg(test)]
std::thread_local! {
    static REFUSE_METADATA: std::cell::Cell<bool> = const { std::cell::Cell::new(false) };
    pub(super) static CANCEL_AFTER_ENCODE: std::cell::Cell<u32> = const { std::cell::Cell::new(0) };
}

#[cfg(test)]
fn write_output(
    source: &Document,
    format: OutputFormat,
    settings: &ImageProcessorSettings,
    destination: &Path,
    cancelled: &std::sync::atomic::AtomicBool,
    first_profile: Option<&pictura_codec::Profile>,
) -> Result<PathBuf, String> {
    let parent = destination.parent().ok_or("Output directory is missing.")?;
    let directory = super::image_processor_directory::OutputDirectory::open_existing(parent)
        .map_err(|error| error.to_string())?;
    let name = destination
        .file_name()
        .ok_or("Output filename is missing.")?;
    write_output_in_directory(
        source,
        format,
        settings,
        &directory,
        Path::new(name),
        cancelled,
        first_profile,
    )
}

pub(super) fn write_output_in_directory(
    source: &Document,
    format: OutputFormat,
    settings: &ImageProcessorSettings,
    directory: &super::image_processor_directory::OutputDirectory,
    filename: &Path,
    cancelled: &std::sync::atomic::AtomicBool,
    first_profile: Option<&pictura_codec::Profile>,
) -> Result<PathBuf, String> {
    if cancelled.load(std::sync::atomic::Ordering::Acquire) {
        return Err("Image Processor cancelled.".into());
    }
    settings.validate().map_err(str::to_string)?;
    directory
        .destination(filename)
        .map_err(|error| error.to_string())?;
    let mut prepared =
        prepare_output(source, format, settings, first_profile).map_err(str::to_string)?;
    let doc = &mut prepared.document;
    let icc = if settings.include_icc {
        match pictura_render::document_color_mode(doc) {
            ColorMode::Rgb => Some(
                doc.source
                    .working_profile()
                    .as_ref()
                    .map(|value| value.to_vec())
                    .unwrap_or_else(|| pictura_codec::Profile::srgb().to_icc()),
            ),
            ColorMode::Cmyk => pictura_codec::document_cmyk_profile(doc).map(|p| p.to_icc()),
            _ => None,
        }
    } else {
        None
    };
    let save_options = pictura_codec::SaveOptions {
        tiff_compression: if settings.tiff_lzw { 2 } else { 0 },
        icc,
        ..Default::default()
    };
    let cost = match format {
        OutputFormat::Psd => super::save_gate::save_cost(doc),
        OutputFormat::Jpeg => super::save_gate::qt_raster_cost(doc),
        OutputFormat::Tiff => {
            super::save_gate::raster_save_cost(doc, pictura_codec::SaveKind::Tiff, &save_options)
        }
    };
    let _encoder_reservation = super::save_gate::reserve_save_checked(&cost)
        .map_err(|_| "Not enough memory to encode the output.".to_string())?;
    let mut temp = directory.stage().map_err(|error| error.to_string())?;
    let mut file = BufWriter::new(temp.file());
    match format {
        OutputFormat::Psd => {
            if settings.include_icc {
                if let Some(ref icc) = save_options.icc {
                    pictura_codec::embed_document_icc(doc, icc);
                }
            }
            super::super::impl_core::save_jobs::prepare_compatibility_save(
                doc,
                settings.maximize_compatibility,
                true,
            );
            let mut view = pictura_render::save_view(doc);
            if !settings.include_icc {
                pictura_codec::remove_document_profile(view.to_mut());
            }
            pictura_codec::write_psd_to(&mut file, &view, false, None)
                .map_err(|error| error.to_string())?;
        }
        OutputFormat::Tiff => {
            let composite = save_composite(doc, false);
            doc.composite
                .replace(composite)
                .map_err(|error| error.to_string())?;
            pictura_codec::write_tiff_to(&mut file, doc, &save_options)
                .map_err(|error| error.to_string())?;
        }
        OutputFormat::Jpeg => {
            let buffer = super::super::helpers_composite::current_buffer(doc, false);
            let rgba = super::super::helpers_composite::buffer_to_rgba_bytes(&buffer);
            let mut rgb = Vec::with_capacity(rgba.len() / 4 * 3);
            for pixel in rgba.as_chunks::<4>().0 {
                let alpha = u16::from(pixel[3]);
                for component in &pixel[..3] {
                    rgb.push(
                        ((u16::from(*component) * alpha + 255 * (255 - alpha) + 127) / 255) as u8,
                    );
                }
            }
            let quality = jpeg_quality(settings.quality).ok_or("Invalid JPEG quality.")?;
            let encoded = super::super::pdf_export::ffi::encode_jpeg(
                &rgb,
                doc.width as i32,
                doc.height as i32,
                3,
                i32::from(quality),
            );
            if encoded.is_empty() {
                return Err("Could not encode JPEG.".into());
            }
            #[cfg(test)]
            CANCEL_AFTER_ENCODE.with(|count| {
                let remaining = count.get();
                if remaining > 0 {
                    count.set(remaining - 1);
                    if remaining == 1 {
                        cancelled.store(true, std::sync::atomic::Ordering::Release);
                    }
                }
            });
            if cancelled.load(std::sync::atomic::Ordering::Acquire) {
                return Err("Image Processor cancelled.".into());
            }
            #[cfg(test)]
            if REFUSE_METADATA.with(|flag| flag.get()) {
                return Err("Not enough memory to add JPEG metadata.".into());
            }
            let metadata_estimate = u64::try_from(encoded.len())
                .ok()
                .and_then(|bytes| bytes.checked_mul(2))
                .and_then(|bytes| {
                    u64::try_from(doc.image_resources.len())
                        .ok()
                        .and_then(|size| size.checked_mul(2))
                        .and_then(|size| bytes.checked_add(size))
                })
                .and_then(|bytes| bytes.checked_add(1024 * 1024))
                .ok_or("JPEG metadata memory estimate overflow.")?;
            let _metadata_reservation = pictura_core::memory::governor()
                .reserve(metadata_estimate, "Image Processor JPEG metadata")
                .map_err(|_| "Not enough memory to add JPEG metadata.")?;
            let mut metadata = pictura_codec::raster_metadata(doc);
            metadata.icc = save_options.icc;
            let bytes = pictura_codec::embed_raster_metadata(&encoded, "jpeg", &metadata)
                .map_err(|error| error.to_string())?;
            file.write_all(&bytes).map_err(|error| error.to_string())?;
        }
    }
    if cancelled.load(std::sync::atomic::Ordering::Acquire) {
        return Err("Image Processor cancelled.".into());
    }
    file.flush().map_err(|error| error.to_string())?;
    drop(file);
    temp.file().sync_all().map_err(|error| error.to_string())?;
    super::image_processor_publish::publish_unique(&mut temp, filename, cancelled)
        .map_err(|error| error.to_string())
}

#[cfg(test)]
#[path = "image_processor_write_tests.rs"]
mod tests;

#[cfg(test)]
#[path = "image_processor_write_oracles.rs"]
mod oracles;
