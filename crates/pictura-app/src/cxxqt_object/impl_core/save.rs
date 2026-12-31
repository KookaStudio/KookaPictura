//! Document save: native PSD/PSB through the worker job, GIF through the web
//! encoder, raster with the per-document profile choice, and the engine Save As
//! writers. A copy writes the same bytes without recording the path or clearing
//! modified.

use super::*;
use crate::cxxqt_object::image_view::current_buffer;
use crate::cxxqt_object::PictureViewRust;
use pictura_codec::{SaveFormat, SaveRoute};
use pictura_core::{ColorMode, Samples};
use pictura_render::planar::buffer_to_rgba_bytes;
use std::path::Path;

pub(in crate::cxxqt_object) fn pcx_has_transparency(doc: &pictura_core::Document) -> bool {
    let (width, height) = (doc.width as usize, doc.height as usize);
    if doc.layers.is_empty() {
        let channels = doc.composite.channels as usize;
        let alpha = match channels {
            2 => 1,
            4 => 3,
            _ => return false,
        };
        let rows = pictura_render::band_rows(width) as usize;
        for y in (0..height).step_by(rows.max(1)) {
            let count = rows.min(height - y);
            let mut samples = vec![0; width * count];
            doc.composite.data.read_rect_into(
                0..width,
                alpha * height + y..alpha * height + y + count,
                width,
                &mut samples,
            );
            if samples.iter().any(|&v| v != 255) {
                return true;
            }
        }
        return false;
    }
    let rect = pictura_core::PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    let mut transparent = false;
    pictura_render::stream_composite(doc, rect, pictura_render::band_rows(width), |_, band| {
        if !transparent {
            let n = band.width as usize * band.height as usize;
            let mut alpha = vec![0; n];
            band.data.read_into(3 * n, &mut alpha);
            transparent = alpha.iter().any(|&v| v != 255);
        }
    });
    transparent
}

pub(in crate::cxxqt_object) fn iff_has_too_many_colors(doc: &pictura_core::Document) -> bool {
    if doc.source.mode().unwrap_or(doc.mode) != ColorMode::Rgb {
        return false;
    }
    let rect = pictura_core::PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    let mut colors = std::collections::HashSet::new();
    let mut too_many = false;
    pictura_render::stream_composite(
        doc,
        rect,
        pictura_render::band_rows(doc.width as usize),
        |_, band| {
            if too_many {
                return;
            }
            let n = band.width as usize * band.height as usize;
            let channels = usize::from(band.channels).min(4);
            let mut planes: Vec<Vec<u8>> = (0..channels).map(|_| vec![0u8; n]).collect();
            for (channel, plane) in planes.iter_mut().enumerate() {
                band.data.read_into(channel * n, plane);
            }
            for i in 0..n {
                let r = planes.first().map_or(0, |plane| plane[i]);
                let g = planes.get(1).map_or(0, |plane| plane[i]);
                let b = planes.get(2).map_or(0, |plane| plane[i]);
                let a = planes.get(3).map_or(255, |plane| plane[i]);
                let over = |value: u8| {
                    ((u32::from(value) * u32::from(a) + 255 * (255 - u32::from(a)) + 127) / 255)
                        as u8
                };
                colors.insert([over(r), over(g), over(b)]);
                if colors.len() > 256 {
                    too_many = true;
                    break;
                }
            }
        },
    );
    too_many
}

/// Why the bytes are written. Only `Copy` changes the engine bookkeeping.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum SaveIntent {
    Save,
    Copy,
}

/// Resolve the save format for a call. An explicit catalog id wins; otherwise
/// the path suffix decides. The remembered `save_options.kind` is deliberately
/// not an input: a stale EPS/DCS choice must not route a later path.
pub(super) fn save_format_for_save(format_id: i32, suffix: &str) -> Option<SaveFormat> {
    let suffix_format = SaveFormat::from_suffix(suffix);
    if format_id == -1 {
        return suffix_format;
    }
    let format = SaveFormat::from_id(format_id)?;
    suffix_format.is_some().then_some(format)
}

impl qobject::PictureView {
    pub fn save(mut self: Pin<&mut Self>, path: &QString) -> bool {
        self.as_mut().save_with_intent(path, SaveIntent::Save, -1)
    }

    pub fn save_copy(mut self: Pin<&mut Self>, path: &QString) -> bool {
        self.as_mut().save_with_intent(path, SaveIntent::Copy, -1)
    }

    /// Save with a format the shell resolved. `format_id` is a catalog ordinal;
    /// `-1` resolves from the path.
    pub(in crate::cxxqt_object) fn save_as_format(
        mut self: Pin<&mut Self>,
        path: &QString,
        format_id: i32,
        copy: bool,
    ) -> bool {
        let intent = if copy {
            SaveIntent::Copy
        } else {
            SaveIntent::Save
        };
        self.as_mut().save_with_intent(path, intent, format_id)
    }

    fn save_with_intent(
        mut self: Pin<&mut Self>,
        path: &QString,
        intent: SaveIntent,
        format_id: i32,
    ) -> bool {
        if self.rust().session.read_only() {
            return false;
        }
        self.as_mut().settle_pending_composite();
        let path_string = path.to_string();
        self.as_mut().rust_mut().session.skipped_xmp_mirror = false;
        self.as_mut().rust_mut().session.history_log_save_warning = None;
        if crate::history_log::destination_conflicts(&path_string)
            || super::super::open_jobs::compatibility::destination_is_protected(Path::new(
                &path_string,
            ))
        {
            return false;
        }
        if Path::new(&path_string)
            .extension()
            .is_none_or(|extension| extension.is_empty())
        {
            return false;
        }
        let suffix = format_for_path(&path_string);
        let commit = intent != SaveIntent::Copy;
        let Some(format) = save_format_for_save(format_id, &suffix) else {
            return false;
        };
        match format.route() {
            SaveRoute::Pdf => super::super::pdf_export::save_with_last_options(
                self,
                &QString::from(path_string.as_str()),
                commit,
            ),
            SaveRoute::Native => {
                if !super::save_jobs::save_start_rust(
                    &mut self.as_mut().rust_mut(),
                    &path_string,
                    format.id(),
                    !commit,
                ) {
                    crate::diagnostic_logging::outcome("document.save", false);
                    return false;
                }
                super::save_jobs::save_finish_rust(&mut self.as_mut().rust_mut())
            }
            SaveRoute::AppGif => {
                let written = write_gif(self.as_mut().rust_mut().get_mut(), &path_string);
                crate::diagnostic_logging::outcome("document.save", written);
                if written && commit {
                    let mut rust = self.as_mut().rust_mut();
                    rust.path = Some(path_string);
                    rust.source_format = "gif".to_string();
                    rust.session.mark_saved();
                }
                written
            }
            SaveRoute::Engine(kind) => {
                let written = self.save_engine(kind, &path_string, commit);
                crate::diagnostic_logging::outcome("document.save", written);
                written
            }
            SaveRoute::QtRaster(writer) => {
                let written = self.as_mut().save_qt_raster(&path_string, writer, commit);
                crate::diagnostic_logging::outcome("document.save", written);
                written
            }
        }
    }

    fn save_qt_raster(
        mut self: Pin<&mut Self>,
        path_string: &str,
        format: &'static str,
        commit: bool,
    ) -> bool {
        let native = false;
        let embed = {
            let rust = self.rust();
            rust.save
                .embed_profile()
                .unwrap_or_else(|| super::super::color_management::save_embed_default(rust, native))
        };
        let dirty = self.rust().session.dirty && !self.rust().native_pixels.merged();
        let gpu_compute = self.rust().gpu_compute;
        let options = self.rust().save.raster().unwrap_or_default();
        let keeps_working = format == "JPG";
        let (rgba, width, height, metadata, history, omitted) = {
            let mut rust = self.as_mut().rust_mut();
            let session = &mut rust.session;
            let Some(doc) = session.doc.as_mut() else {
                return false;
            };
            super::super::helpers::memory_gate::clear();
            // ponytail: Qt's encoders take the whole image; the gate counts it.
            let Some(_reservation) = super::super::helpers::save_gate::reserve_save(
                &super::super::helpers::save_gate::qt_raster_cost(doc),
            ) else {
                return false;
            };
            if dirty {
                pictura_render::refresh_native_composite(doc);
            }
            let buffer = current_buffer(doc, gpu_compute);
            let rgba = if keeps_working {
                buffer_to_rgba_bytes(&buffer)
            } else {
                let srgb = pictura_codec::buffer_to_srgb(doc, &buffer);
                buffer_to_rgba_bytes(&srgb)
            };
            let mut metadata = pictura_codec::raster_metadata(doc);
            let (history, omitted) = if keeps_working {
                match session
                    .history_log
                    .stage_bytes(metadata.xmp.as_deref(), pictura_codec::JPEG_XMP_MAX_BYTES)
                {
                    Ok(history) => {
                        if let Some(staged) = &history {
                            metadata.xmp = Some(staged.packet().as_bytes().to_vec());
                        }
                        (history, false)
                    }
                    Err(()) => (None, true),
                }
            } else {
                (None, false)
            };
            metadata.vanishing_point = store_planes(session.vanishing_planes.as_deref(), doc);
            if keeps_working && embed {
                metadata.icc = Some(if doc.source.mode() == Some(ColorMode::Cmyk) {
                    pictura_codec::Profile::srgb().to_icc()
                } else {
                    doc.source
                        .working_profile()
                        .clone()
                        .unwrap_or_else(|| pictura_codec::Profile::srgb().to_icc().into())
                        .to_vec()
                });
            }
            (
                rgba,
                buffer.width,
                buffer.height,
                metadata,
                history,
                omitted,
            )
        };
        if !super::super::export::write_raster_with_metadata(
            &rgba,
            width,
            height,
            path_string,
            format,
            &metadata,
            &options,
        ) {
            return false;
        }
        let mut view = self.as_mut().rust_mut();
        view.session.history_log_save_warning =
            omitted.then_some(crate::history_log::APPEND_OMITTED);
        if commit {
            acknowledge_raster_history(&mut view, history, path_string);
            view.path = Some(path_string.to_string());
            view.session.mark_saved();
        }
        true
    }

    fn save_engine(
        mut self: Pin<&mut Self>,
        kind: pictura_codec::SaveKind,
        path: &str,
        commit: bool,
    ) -> bool {
        let pending = self.as_mut().rust_mut().save.take_matching(kind, commit);
        let transient_embed_profile = pending
            .as_ref()
            .and_then(|settings| settings.transient_embed_profile);
        let settings = pending.or_else(|| self.rust().save.options().clone());
        let mut options = match settings {
            Some(settings) if settings.kind == kind.code() => settings.options,
            _ => {
                let old = self.rust().save.raster().unwrap_or_default();
                let mut options = pictura_codec::SaveOptions::default().with_defaults();
                options.png_compression = (old.compression.clamp(0, 100) / 11) as u8;
                match old.compression {
                    0 => options.tiff_compression = 0,
                    1 => options.tiff_compression = 2,
                    5 => options.tiff_compression = 4,
                    _ => {}
                }
                options.tiff_jpeg_quality = (old.quality.clamp(0, 100) * 12 / 100) as u8;
                options.tiff_transparency = old.matte != 0xFFFFFF;
                options
            }
        };
        let embed_profile = if matches!(
            kind,
            pictura_codec::SaveKind::Tiff
                | pictura_codec::SaveKind::Jp2
                | pictura_codec::SaveKind::Avif
        ) {
            let rust = self.rust();
            transient_embed_profile
                .or(rust.save.embed_profile())
                .unwrap_or_else(|| super::super::color_management::save_embed_default(rust, false))
        } else {
            false
        };
        let native_current = self.rust().native_pixels.jpeg2000()
            && matches!(
                kind,
                pictura_codec::SaveKind::Jp2 | pictura_codec::SaveKind::J2k
            );
        let dirty =
            self.rust().session.dirty && !self.rust().native_pixels.merged() && !native_current;
        let mut rust = self.as_mut().rust_mut();
        let Some(doc_ref) = rust.session.doc.as_ref() else {
            return false;
        };
        let exr = kind == pictura_codec::SaveKind::Exr;
        if exr && !pictura_codec::supports_exr(doc_ref) {
            return false;
        }
        let mut doc = doc_ref.clone();
        let (history, omitted) = if kind == pictura_codec::SaveKind::Tiff {
            match rust.session.history_log.stage_document(&mut doc) {
                Ok(history) => (history, false),
                Err(()) => (None, true),
            }
        } else {
            (None, false)
        };
        if crate::history::unreadable_tiles(&doc) > 0 {
            super::super::helpers::memory_gate::refuse_for_scratch();
            return false;
        }
        let unreadable_before = pictura_core::memory::eviction::unreadable_reads();
        if dirty && !exr {
            pictura_render::refresh_native_composite(&mut doc);
        }
        let vanishing = super::super::filter_tools::store_planes(
            rust.session.vanishing_planes.as_deref(),
            &doc,
        );
        pictura_codec::set_vanishing_point_data(&mut doc, vanishing.as_deref());
        super::super::helpers::memory_gate::clear();
        let Some(_reservation) = super::super::helpers::save_gate::reserve_save(
            &super::super::helpers::save_gate::raster_save_cost(&doc, kind, &options),
        ) else {
            return false;
        };
        let source_mode = doc.source.mode().unwrap_or(doc.mode);
        let srgb = matches!(
            kind,
            pictura_codec::SaveKind::Png
                | pictura_codec::SaveKind::Bmp
                | pictura_codec::SaveKind::Tga
                | pictura_codec::SaveKind::Gif
                | pictura_codec::SaveKind::Eps
                | pictura_codec::SaveKind::Dcs
                | pictura_codec::SaveKind::Pict
                | pictura_codec::SaveKind::Pcx
                | pictura_codec::SaveKind::Iff
        ) && source_mode == ColorMode::Rgb;
        if !native_current && !exr {
            doc.composite
                .replace(save_composite(&doc, srgb))
                .expect("valid composite");
        }
        if embed_profile {
            let mode = doc.source.mode().unwrap_or(doc.mode);
            options.icc = match mode {
                ColorMode::Cmyk if kind == pictura_codec::SaveKind::Tiff => {
                    pictura_codec::document_cmyk_profile(&doc).map(|profile| profile.to_icc())
                }
                ColorMode::Grayscale
                    if matches!(
                        kind,
                        pictura_codec::SaveKind::Jp2 | pictura_codec::SaveKind::Avif
                    ) =>
                {
                    doc.source
                        .working_profile()
                        .as_ref()
                        .map(|profile| profile.to_vec())
                }
                ColorMode::Indexed
                    if matches!(
                        kind,
                        pictura_codec::SaveKind::Jp2 | pictura_codec::SaveKind::Avif
                    ) =>
                {
                    Some(
                        doc.source
                            .working_profile()
                            .clone()
                            .unwrap_or_else(|| pictura_codec::Profile::srgb().to_icc().into())
                            .to_vec(),
                    )
                }
                ColorMode::Rgb => Some(
                    doc.source
                        .working_profile()
                        .clone()
                        .unwrap_or_else(|| pictura_codec::Profile::srgb().to_icc().into())
                        .to_vec(),
                ),
                _ => None,
            };
        }
        let jpeg = |samples: &[u8], width: u32, height: u32, components: u8, quality: u8| {
            let bytes = super::super::pdf_export::ffi::encode_jpeg(
                samples,
                width as i32,
                height as i32,
                i32::from(components),
                i32::from(quality),
            );
            (!bytes.is_empty()).then_some(bytes)
        };
        let guard = || {
            if pictura_core::memory::eviction::unreadable_reads() != unreadable_before
                && crate::history::unreadable_tiles(&doc) > 0
            {
                super::super::helpers::memory_gate::refuse_for_scratch();
                false
            } else {
                true
            }
        };
        let saved = if exr {
            let merged = rust.native_pixels.merged();
            scene_pixels(&doc, merged).is_some_and(|pixels| {
                pictura_codec::save_exr(&doc, &pixels, options.exr, Path::new(path), Some(&guard))
                    .is_ok()
            })
        } else {
            pictura_codec::save_document_with_jpeg_guarded(
                kind,
                &doc,
                &options,
                Path::new(path),
                Some(&jpeg),
                Some(&guard),
            )
            .is_ok()
        };
        if !saved {
            return false;
        }
        rust.session.history_log_save_warning =
            omitted.then_some(crate::history_log::APPEND_OMITTED);
        if commit {
            acknowledge_raster_history(&mut rust, history, path);
            rust.path = Some(path.to_string());
            if exr {
                rust.save.exr_source =
                    Some(super::super::open_jobs::ExrSource::saved(path, options.exr));
            }
            rust.source_format = if kind == pictura_codec::SaveKind::Dcs {
                "dcs".to_string()
            } else {
                Path::new(path)
                    .extension()
                    .map(|e| e.to_string_lossy().to_ascii_lowercase())
                    .unwrap_or_else(|| "psd".to_string())
            };
            rust.session.mark_saved();
        }
        true
    }
}

/// A 32-bit document's flattened float pixels in its own space, read a band at
/// a time.
fn scene_pixels(doc: &pictura_core::Document, use_merged: bool) -> Option<Vec<[f32; 4]>> {
    let rows = pictura_render::band_rows(doc.width as usize);
    let mut pixels = Vec::with_capacity(doc.width as usize * doc.height as usize);
    for top in (0..doc.height).step_by(rows as usize) {
        let rect = pictura_core::PsdRect {
            top: top as i32,
            left: 0,
            bottom: (top + rows).min(doc.height) as i32,
            right: doc.width as i32,
        };
        pixels.extend(pictura_render::hdr_scene_region(doc, rect, use_merged)?);
    }
    Some(pixels)
}

fn acknowledge_raster_history(
    rust: &mut PictureViewRust,
    staged: Option<crate::history_log::StagedHistory>,
    path: &str,
) {
    let session = &mut rust.session;
    if let (Some(history), Some(doc)) = (staged, session.doc.as_mut()) {
        if !session.history_log.acknowledge(doc, history) {
            session.history_log_save_warning = Some(crate::history_log::REBASE_FAILED);
        }
    }
    session.history_log.set_filename(path);
}

/// The composite a save writer consumes, composited a band at a time into a
/// tiled planar buffer (#1320): uniform tiles cost nothing and dense ones can
/// be packed or spilled while the writer reads them. sRGB-only writers convert
/// a profiled working-space composite band by band; TIFF/Raw retain the
/// working/mode samples. A layerless document keeps its stored channel layout.
pub(in crate::cxxqt_object) fn save_composite(
    doc: &pictura_core::Document,
    srgb: bool,
) -> pictura_core::PixelBuffer {
    let convert = srgb && doc.source.working_profile().is_some();
    let (w, h) = (doc.width as usize, doc.height as usize);
    let channels = if doc.layers.is_empty() {
        doc.composite.channels as usize
    } else {
        4
    };
    let mut data = pictura_core::Plane::filled(w, h, channels.max(1), 0u8);
    let mut put = |offset: usize, band: &pictura_core::PixelBuffer| {
        let band = if convert {
            pictura_codec::buffer_to_srgb(doc, band)
        } else {
            std::borrow::Cow::Borrowed(band)
        };
        let rows = band.height as usize;
        let n = w * rows;
        let mut samples = vec![0u8; n];
        for c in 0..channels.min(band.channels as usize) {
            band.data.read_into(c * n, &mut samples);
            let top = c * h + offset;
            data.write_rect_from(0..w, top..top + rows, w, &samples);
        }
        data.settle();
    };
    let rows = pictura_render::band_rows(w) as usize;
    if doc.layers.is_empty() {
        if !convert {
            return doc.composite.buffer().clone();
        }
        let mut band_data = Vec::new();
        for y0 in (0..h).step_by(rows.max(1)) {
            let band_rows = rows.min(h - y0);
            band_data.clear();
            let mut plane = vec![0u8; w * band_rows];
            for c in 0..channels {
                doc.composite.data.read_rect_into(
                    0..w,
                    c * h + y0..c * h + y0 + band_rows,
                    w,
                    &mut plane,
                );
                band_data.extend_from_slice(&plane);
            }
            let band = pictura_core::PixelBuffer {
                width: doc.width,
                height: band_rows as u32,
                channels: channels as u8,
                data: std::mem::take(&mut band_data).into(),
            };
            put(y0, &band);
        }
    } else {
        let whole = pictura_core::PsdRect {
            top: 0,
            left: 0,
            bottom: h as i32,
            right: w as i32,
        };
        pictura_render::stream_composite(doc, whole, rows as u32, |offset, band| {
            put(offset as usize, &band)
        });
    }
    pictura_core::PixelBuffer {
        width: doc.width,
        height: doc.height,
        channels: channels.max(1) as u8,
        data,
    }
}

/// Write `path` as a single-frame GIF89a. The retained Indexed source is used
/// only while it still expands to the current composite; otherwise the 8-bit
/// sRGB composite is quantized with the remembered palette settings.
pub(in crate::cxxqt_object) fn write_gif(rust: &mut PictureViewRust, path: &str) -> bool {
    let gpu_compute = rust.gpu_compute;
    let dirty = rust.session.dirty && !rust.native_pixels.merged();
    let options = rust.save.gif().unwrap_or_default();
    let unreadable_before = pictura_core::memory::eviction::unreadable_reads();
    let bytes = {
        let session = &mut rust.session;
        let Some(doc) = session.doc.as_mut() else {
            return false;
        };
        if doc.width == 0 || doc.height == 0 || doc.width > 65_535 || doc.height > 65_535 {
            return false;
        }
        super::super::helpers::memory_gate::clear();
        // ponytail: the quantizer reads every pixel at once; the gate counts it.
        let Some(_reservation) = super::super::helpers::save_gate::reserve_save(
            &super::super::helpers::save_gate::gif_cost(doc),
        ) else {
            return false;
        };
        // A tile lost from scratch reads back as defaults; committing those
        // bytes would overwrite a good GIF with a damaged one (#1217).
        if crate::history::unreadable_tiles(doc) > 0 {
            super::super::helpers::memory_gate::refuse_for_scratch();
            return false;
        }
        if dirty {
            pictura_render::refresh_native_composite(doc);
        }
        let bytes = if pictura_codec::gif_indexed_source_is_current(doc) {
            let Some(palette) = doc.source.palette() else {
                return false;
            };
            let Some(planes) = doc.source.planes().as_ref() else {
                return false;
            };
            let Samples::U8(samples) = &planes.samples else {
                return false;
            };
            let plane = doc.width as usize * doc.height as usize;
            let Some(indices) = samples.as_slice().get(..plane) else {
                return false;
            };
            let highest = indices.iter().copied().max().unwrap_or(0) as usize;
            let (_, transparent) = pictura_codec::indexed_metadata(doc);
            let minimum = transparent.map_or(2, |i| (usize::from(i) + 1).max(2));
            let count = (highest + 1).max(minimum);
            let palette = (0..count)
                .map(|i| {
                    let alpha = if transparent == Some(i as u8) { 0 } else { 255 };
                    [palette[i], palette[256 + i], palette[512 + i], alpha]
                })
                .collect();
            pictura_codec::encode_gif(
                &pictura_codec::Indexed {
                    width: doc.width,
                    height: doc.height,
                    palette,
                    indices: indices.to_vec(),
                },
                options.interlaced,
            )
        } else {
            let buffer = current_buffer(doc, gpu_compute);
            let srgb = pictura_codec::buffer_to_srgb(doc, &buffer);
            let rgba = buffer_to_rgba_bytes(&srgb);
            let indexed =
                pictura_codec::quantize(&rgba, doc.width, doc.height, options.palette_options());
            pictura_codec::encode_gif(&indexed, options.interlaced)
        };
        // A tile can be lost while encoding, after the preflight. Reject the
        // encoded bytes before the atomic write for the same reason.
        if pictura_core::memory::eviction::unreadable_reads() != unreadable_before
            && crate::history::unreadable_tiles(doc) > 0
        {
            return false;
        }
        bytes
    };
    super::super::helpers::safe_io::write_atomically(path, &bytes, false).is_ok()
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_codec::{ColorReduction, Dither, PaletteOptions};
    use std::sync::atomic::{AtomicU64, Ordering};

    #[test]
    fn iff_quantization_detection_counts_composited_colors() {
        let flat = pictura_core::Document::from_rgba("flat", 1, 1, &[1, 2, 3, 255]);
        assert!(!iff_has_too_many_colors(&flat));
        let mut rgba = Vec::new();
        for i in 0..17 * 16u32 {
            rgba.extend_from_slice(&[(i % 256) as u8, (i / 256) as u8, 0, 255]);
        }
        let many = pictura_core::Document::from_rgba("many", 17, 16, &rgba);
        assert!(iff_has_too_many_colors(&many));
    }

    #[test]
    fn pcx_transparency_detection_uses_composited_alpha() {
        let opaque = pictura_core::Document::from_rgba("opaque", 1, 1, &[1, 2, 3, 255]);
        let clear = pictura_core::Document::from_rgba("clear", 1, 1, &[1, 2, 3, 0]);
        assert!(!pcx_has_transparency(&opaque));
        assert!(pcx_has_transparency(&clear));
    }

    #[test]
    fn save_composite_converts_profiled_rgb_for_srgb_writers() {
        let mut doc = pictura_core::Document::from_rgba("srgb", 1, 1, &[200, 100, 50, 255]);
        pictura_codec::assign_document_profile(&mut doc, &pictura_codec::Profile::adobe_rgb());
        let native = save_composite(&doc, false);
        let srgb = save_composite(&doc, true);
        assert_ne!(native.data, srgb.data, "the working profile is converted");
        let expected = pictura_codec::buffer_to_srgb(&doc, &native).into_owned();
        assert_eq!(srgb.data, expected.data);
    }

    #[test]
    fn save_composite_equals_the_whole_composite() {
        let (w, h) = (37u32, 300u32);
        let rgba: Vec<u8> = (0..w * h * 4).map(|i| (i * 7 % 251) as u8).collect();
        let mut doc = pictura_core::Document::from_rgba("Layer 0", w, h, &rgba);
        let mut top = doc.layers[0].clone();
        top.opacity = 100;
        for channel in top.channels_mut() {
            let flipped: Vec<u8> = channel.data.iter().copied().rev().collect();
            channel.data = flipped.into();
        }
        doc.layers.push(top).expect("a second layer");
        pictura_codec::assign_document_profile(&mut doc, &pictura_codec::Profile::adobe_rgb());
        let whole = current_buffer(&doc, false);
        for srgb in [false, true] {
            let expected = if srgb {
                pictura_codec::buffer_to_srgb(&doc, &whole).into_owned()
            } else {
                whole.clone()
            };
            let banded = save_composite(&doc, srgb);
            assert_eq!(banded.channels, expected.channels);
            assert_eq!(banded.data.to_vec(), expected.data.to_vec(), "srgb {srgb}");
        }
    }

    static NEXT: AtomicU64 = AtomicU64::new(1);

    fn path(name: &str) -> String {
        let dir = std::env::temp_dir().join(format!(
            "pictura-gif-save-{}-{}",
            std::process::id(),
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        std::fs::create_dir_all(&dir).unwrap();
        dir.join(name).to_string_lossy().into_owned()
    }

    fn rgb_doc(width: u32, height: u32) -> pictura_core::Document {
        let rgba: Vec<u8> = (0..width * height)
            .flat_map(|i| {
                [
                    (i % 251) as u8,
                    ((i * 7) % 251) as u8,
                    ((i * 13) % 251) as u8,
                    255,
                ]
            })
            .collect();
        pictura_core::Document::from_rgba("Layer 0", width, height, &rgba)
    }

    fn options() -> PaletteOptions {
        PaletteOptions {
            reduction: ColorReduction::Selective,
            colors: 16,
            dither: Dither::None,
            amount: 0,
            transparency: false,
            mapped_transparency: false,
            matte: [255, 255, 255],
        }
    }

    fn write(rust: &mut PictureViewRust, name: &str) -> String {
        let target = path(name);
        assert!(write_gif(rust, &target));
        assert_eq!(&std::fs::read(&target).unwrap()[..6], b"GIF89a");
        let _ = std::fs::remove_file(&target);
        target
    }

    #[test]
    fn explicit_format_selects_the_route() {
        assert_eq!(save_format_for_save(-1, "png"), Some(SaveFormat::Png));
        assert_eq!(
            save_format_for_save(SaveFormat::Dcs.id(), "png"),
            Some(SaveFormat::Dcs)
        );
        assert_eq!(save_format_for_save(i32::MAX, "png"), None);
        assert_eq!(save_format_for_save(-2, "png"), None);
        assert_eq!(save_format_for_save(SaveFormat::Png.id(), "xyz"), None);
        assert_eq!(save_format_for_save(-1, "eps"), Some(SaveFormat::Eps));
        assert_eq!(save_format_for_save(-1, "dcs"), None);
        assert_eq!(save_format_for_save(-1, ""), None);
        assert_eq!(
            SaveFormat::Dcs.route(),
            SaveRoute::Engine(pictura_codec::SaveKind::Dcs)
        );
    }

    #[test]
    fn gif_bytes_prefer_the_indexed_source() {
        let mut doc = rgb_doc(4, 4);
        pictura_render::convert_to_indexed(&mut doc, options()).unwrap();
        assert!(pictura_codec::indexed_source_is_current(&doc));

        pictura_codec::set_indexed_metadata(&mut doc, Some(200), None);
        let palette = doc.source.palette().expect("retained palette");
        let plane = doc.width as usize * doc.height as usize;
        let indices = {
            let mut planes = doc.source.planes().clone().expect("retained planes");
            let Samples::U8(samples) = &mut planes.samples else {
                panic!("expected an 8-bit index plane");
            };
            let mut samples = samples.to_vec();
            // The merged store also keeps alpha and document channels after the
            // index plane; GIF reads only the first plane.
            samples.extend(std::iter::repeat_n(0xA5, plane));
            planes.samples = Samples::U8(samples.clone().into());
            doc.source
                .replace_planes(Some(planes))
                .expect("retained index planes");
            samples[..plane].to_vec()
        };
        let highest = indices.iter().copied().max().unwrap_or(0) as usize;
        let count = (highest + 1).clamp(2, 256);
        let palette: Vec<[u8; 4]> = (0..count)
            .map(|i| [palette[i], palette[256 + i], palette[512 + i], 255])
            .collect();
        let expected = pictura_codec::encode_gif(
            &pictura_codec::Indexed {
                width: doc.width,
                height: doc.height,
                palette,
                indices,
            },
            false,
        );

        // A full refresh stores the working RGBA frame; GIF still accepts it
        // while the RGB planes match and alpha stays opaque.
        let mut refreshed = doc.composite.data.get(..3 * plane).unwrap().to_vec();
        refreshed.extend(std::iter::repeat_n(255, plane));
        doc.composite
            .replace(pictura_core::PixelBuffer {
                width: doc.width,
                height: doc.height,
                channels: 4,
                data: refreshed.into(),
            })
            .expect("valid composite");
        assert!(!pictura_codec::indexed_source_is_current(&doc));
        assert!(pictura_codec::gif_indexed_source_is_current(&doc));
        let mut transparent = doc.clone();
        transparent
            .composite
            .edit_data(|data| {
                data.as_mut_slice()[3 * plane] = 254;
            })
            .expect("pixel edit preserves geometry");
        assert!(!pictura_codec::gif_indexed_source_is_current(&transparent));

        let mut rust = PictureViewRust::default();
        rust.session.doc.set(Some(doc));
        rust.session.dirty = true;
        let target = path("indexed.gif");
        assert!(write_gif(&mut rust, &target));
        assert_eq!(std::fs::read(&target).unwrap(), expected);
        let _ = std::fs::remove_file(&target);
    }

    #[test]
    fn gif_retains_transparent_index_above_used_opaque_colors() {
        let mut doc =
            pictura_core::Document::from_rgba("Source", 2, 1, &[255, 0, 0, 255, 0, 0, 0, 0]);
        let mut settings = options();
        settings.transparency = true;
        pictura_render::document_ops::convert_to_indexed_with_forced(
            &mut doc,
            settings,
            &[[255, 0, 0], [0, 255, 0], [0, 0, 255]],
            true,
        )
        .unwrap();
        let palette = doc.source.palette().unwrap();
        let clear = pictura_codec::indexed_metadata(&doc).1.unwrap();
        assert_eq!(clear, 3);
        let Samples::U8(indices) = &doc.source.planes().as_ref().unwrap().samples else {
            panic!("expected indices");
        };
        let expected = pictura_codec::encode_gif(
            &pictura_codec::Indexed {
                width: 2,
                height: 1,
                palette: (0..=usize::from(clear))
                    .map(|i| {
                        [
                            palette[i],
                            palette[256 + i],
                            palette[512 + i],
                            if i == usize::from(clear) { 0 } else { 255 },
                        ]
                    })
                    .collect(),
                indices: indices.to_vec(),
            },
            false,
        );
        let mut rust = PictureViewRust::default();
        rust.session.doc.set(Some(doc));
        rust.session.dirty = true;
        let target = path("transparent-indexed.gif");
        assert!(write_gif(&mut rust, &target));
        assert_eq!(std::fs::read(&target).unwrap(), expected);
        let _ = std::fs::remove_file(&target);
    }

    #[test]
    fn gif_refuses_unreadable_tiles() {
        use crate::cxxqt_object::scratch_rollback::tests::{dense_doc, lose_tiles};
        let mut rust = PictureViewRust::default();
        rust.session.doc.set(Some(dense_doc()));
        rust.session.dirty = true;
        lose_tiles(rust.session.doc.as_ref().unwrap());
        super::super::super::helpers::memory_gate::clear();
        let target = path("unreadable.gif");
        assert!(!write_gif(&mut rust, &target));
        assert!(super::super::super::helpers::memory_gate::edit_refused_for_scratch());
        assert!(
            !std::path::Path::new(&target).exists(),
            "nothing was written"
        );
    }

    #[test]
    fn edited_indexed_source_is_stale() {
        let mut doc = rgb_doc(4, 4);
        pictura_render::convert_to_indexed(&mut doc, options()).unwrap();
        doc.composite
            .edit_data(|data| {
                data.as_mut_slice()[0] ^= 0xFF;
            })
            .expect("pixel edit preserves geometry");
        doc.layers[0].channels_mut()[0].data.as_mut_slice()[0] ^= 0xFF;
        assert!(!pictura_codec::indexed_source_is_current(&doc));
        let mut rust = PictureViewRust::default();
        rust.session.doc.set(Some(doc));
        rust.session.dirty = true;
        write(&mut rust, "edited.gif");
    }

    #[test]
    fn gif_bytes_quantize_the_composite() {
        let mut rust = PictureViewRust::default();
        rust.session.doc.set(Some(rgb_doc(8, 8)));
        rust.session.dirty = true;
        write(&mut rust, "quantized.gif");
    }

    #[test]
    fn gif_bytes_reject_oversized_dimensions() {
        let mut rust = PictureViewRust::default();
        rust.session.doc.set(Some(rgb_doc(70_000, 1)));
        rust.session.dirty = true;
        let target = path("wide.gif");
        assert!(!write_gif(&mut rust, &target));
        assert!(!std::path::Path::new(&target).exists());
    }

    #[test]
    fn gif_write_failure_preserves_previous_file() {
        let mut rust = PictureViewRust::default();
        rust.session.doc.set(Some(rgb_doc(4, 4)));
        rust.session.dirty = true;
        let dir = path("locked.gif");
        std::fs::create_dir_all(&dir).unwrap();
        let target = format!("{dir}/out.gif");
        std::fs::write(&target, b"old bytes").unwrap();
        let mut permissions = std::fs::metadata(&dir).unwrap().permissions();
        permissions.set_readonly(true);
        std::fs::set_permissions(&dir, permissions).unwrap();
        let written = write_gif(&mut rust, &target);
        #[cfg(unix)]
        {
            use std::os::unix::fs::PermissionsExt;
            let permissions = std::fs::Permissions::from_mode(0o700);
            std::fs::set_permissions(&dir, permissions).unwrap();
        }
        #[cfg(not(unix))]
        {
            let mut permissions = std::fs::metadata(&dir).unwrap().permissions();
            permissions.set_readonly(false);
            std::fs::set_permissions(&dir, permissions).unwrap();
        }
        if written {
            // A privileged test runner can write through the directory mode.
            let _ = std::fs::remove_dir_all(&dir);
            return;
        }
        assert_eq!(std::fs::read(&target).unwrap(), b"old bytes");
        let _ = std::fs::remove_dir_all(&dir);
    }
}
