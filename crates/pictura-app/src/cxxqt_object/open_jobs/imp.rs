use super::*;

use super::super::helpers::decode_import;
use super::super::impl_core::format_for_path;
use super::super::state::PictureViewRust;
use crate::history::History;
use crate::layer_target::LayerTarget;
use core::pin::Pin;
use cxx_qt::{CxxQtThread, CxxQtType, Threading};
use cxx_qt_lib::{QString, QStringList};
use pictura_codec::pdf::import::{self as pdf_import, NativeRender, PdfImages, PdfRect, Rendered};
use pictura_codec::{eps, Ghostscript, Policy, Raster, RasterError, Resolution};
use pictura_core::{
    BitDepth, ColorMode, Document, Layer, LockFlags, PsdRect, Samples, SourceChannels, SourcePlanes,
};
use pictura_error::{guard, Error, ErrorCode};
use pictura_render::DocumentComposite;
use std::panic::AssertUnwindSafe;
use std::path::Path;
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Duration;

use super::compatibility::{native_access, source_pixels, NativeCompatibility};

pub(super) fn output_path_protected(path: &QString) -> bool {
    super::compatibility::destination_is_protected(Path::new(&path.to_string()))
}

/// What an open does to the view's file path.
pub(in crate::cxxqt_object) enum OpenedPath {
    /// Assign this path (a document open, or a path-less import).
    Set(Option<String>),
}

/// A decoded document and the view fields that belong with it.
pub(in crate::cxxqt_object) struct OpenedDocument {
    pub(in crate::cxxqt_object) doc: Document,
    pub(in crate::cxxqt_object) history: History,
    pub(in crate::cxxqt_object) target: LayerTarget,
    pub(in crate::cxxqt_object) path: OpenedPath,
    pub(in crate::cxxqt_object) source_format: String,
    pub(in crate::cxxqt_object) pdf_password: Option<String>,
    /// The file's merged image, shown until the first edit (#1218).
    pub(in crate::cxxqt_object) preview: Option<pictura_codec::MergedPreview>,
    pub(in crate::cxxqt_object) compatibility: NativeCompatibility,
    /// What an OpenEXR open keeps about its file.
    pub(in crate::cxxqt_object) exr_source: Option<ExrSource>,
}

/// A PDF probe's outcome.
pub(in crate::cxxqt_object) enum PdfOpen {
    Ok(Box<OpenedDocument>),
    None,
    Password,
    WrongPassword,
}

/// What an import render produces: the legacy RGBA8 raster or a native render.
pub(in crate::cxxqt_object) enum Imported {
    Rgba(Rendered),
    Native(NativeRender),
}

/// The import target as owned Rust data, so it can cross into a worker.
pub(in crate::cxxqt_object) struct ImportSpec {
    width: i32,
    height: i32,
    anti_alias: bool,
    mode: String,
    depth: i32,
    ppi: f64,
    per_cm: bool,
    name: String,
}

impl ImportSpec {
    pub(in crate::cxxqt_object) fn from_target(target: &ImportTarget) -> Self {
        Self {
            width: target.width,
            height: target.height,
            anti_alias: target.anti_alias,
            mode: target.mode.to_string(),
            depth: target.depth,
            ppi: target.ppi,
            per_cm: target.per_cm,
            name: target.name.to_string(),
        }
    }

    fn color_mode(&self) -> ColorMode {
        match self.mode.as_str() {
            "grayscale" => ColorMode::Grayscale,
            "cmyk" => ColorMode::Cmyk,
            "lab" => ColorMode::Lab,
            _ => ColorMode::Rgb,
        }
    }

    fn bit_depth(&self) -> BitDepth {
        if self.depth >= 16 {
            BitDepth::Sixteen
        } else {
            BitDepth::Eight
        }
    }

    fn wants_native(&self) -> bool {
        self.color_mode() == ColorMode::Cmyk || self.bit_depth() == BitDepth::Sixteen
    }
}

/// Apply a decoded document to a view on the GUI thread.
pub(in crate::cxxqt_object) fn apply_opened(rust: &mut PictureViewRust, opened: OpenedDocument) {
    let jpeg2000 = matches!(opened.source_format.as_str(), "jp2" | "j2k");
    rust.replace_document(
        Some(opened.doc),
        opened.history,
        opened.target,
        opened.pdf_password,
    );
    rust.native_pixels.set_jpeg2000(
        jpeg2000
            && rust.session.doc.as_ref().is_some_and(|doc| {
                (doc.source.depth() == Some(BitDepth::Sixteen) && doc.source.planes().is_some())
                    || doc.source.jpeg2000_indexed().is_some()
            }),
    );
    rust.native_pixels
        .set_merged(rust.session.doc.as_ref().is_some_and(|doc| {
            pictura_render::supports_hdr_scene(doc)
                && doc.composite.merged_output()
                && doc.source.planes().is_some()
        }));
    rust.native_pixels.record(rust.session.history.current_id());
    // After the replace, whose display reset drops any preview.
    *rust.tiles.preview.get_mut() = opened.preview;
    rust.session.set_compatibility(opened.compatibility);
    let OpenedPath::Set(path) = opened.path;
    rust.path = path;
    rust.source_format = opened.source_format;
    rust.save.exr_source = opened.exr_source;
    rust.session.mark_saved();
}

/// `File > Revert`: the synchronous in-place reload.
pub(super) fn revert(view: Pin<&mut PictureView>, path: &QString) -> bool {
    view.revert(path)
}

pub(super) fn history_for(doc: &mut Document, target: &LayerTarget, label: &str) -> History {
    let mut history = History::default();
    history.capture_live(doc, &None, target, label);
    history
}

/// Bring the stored composite up to the layers after a decode, unless the
/// file retained native samples and a merged composite. A retained store is
/// the conversion source and keeps values above white; leaving the file's
/// merged composite (the store's 8-bit narrowing) in place lets
/// `convert_depth` see that store as current. A layered RGB document keeps no
/// composite: the file's merged image is released and the display tiles
/// composite what is shown (#1216).
pub(super) fn store_opened_composite(doc: &mut Document, gpu: bool) {
    let started = std::time::Instant::now();
    if doc.source.planes().is_some() && doc.composite.merged_output() {
        crate::cxxqt_object::helpers::paint_timing::record(
            "opening_composite_skipped",
            started.elapsed(),
        );
        return;
    }
    DocumentComposite::new(doc).refresh(pictura_render::CompositeScope::Full, gpu);
    crate::cxxqt_object::helpers::paint_timing::record("opening_composite", started.elapsed());
}

mod exr;
mod jpeg2000;
mod native;
mod policy;
mod svg;
pub use exr::image_refusal;
pub(in crate::cxxqt_object) use exr::ExrSource;
use native::{decode_native, OPEN_REFUSED_FOR_MEMORY};
pub(in crate::cxxqt_object) use native::{
    decode_psd, decode_psd_options, open_budget, open_refused_for_memory,
};
use policy::apply_raster_policy;
pub(in crate::cxxqt_object) use policy::placed_in_document_space;
#[cfg(test)]
use policy::{apply_raster_profile, convert_gray_tagged_raster};
pub(in crate::cxxqt_object) use policy::{open_options, view_open_options};
pub use svg::open_svg_start;

/// Finish an imported raster document. When every decoded pixel is opaque the
/// single `from_rgba` layer becomes the locked `Background` and its redundant
/// alpha channel is dropped; otherwise the regular alpha layer named from the
/// file stem is left untouched.
pub(in crate::cxxqt_object) fn finalize_import(doc: &mut Document, rgba: &[u8]) {
    if !rgba.as_chunks::<4>().0.iter().all(|px| px[3] == 255) {
        return;
    }
    if let Some(layer) = doc.layers.last_mut() {
        make_background(layer);
    }
}

/// Turn the opaque `layer` into the locked `Background`, dropping its
/// redundant alpha channel.
pub(in crate::cxxqt_object) fn make_background(layer: &mut Layer) {
    layer.name = "Background".to_string();
    layer.background = true;
    layer.lock = LockFlags::default()
        .with(LockFlags::TRANSPARENCY, true)
        .with(LockFlags::POSITION, true);
    layer.channels_mut().retain(|channel| channel.id != -1);
}

/// Convert a placed raster's decoded pixels to the host sRGB working space
/// when it carries a non-sRGB RGB ICC profile. Place always converts, so the
/// resulting layer is in the document's working space.
pub(in crate::cxxqt_object) fn convert_placed_rgba(
    bytes: &[u8],
    rgba: Vec<u8>,
    width: u32,
    height: u32,
    policy: Policy,
) -> Vec<u8> {
    if policy == Policy::Off {
        return rgba;
    }
    let probe = pictura_codec::probe_raster_profile(bytes);
    let Some(icc) = probe.embedded else {
        return rgba;
    };
    if probe.is_srgb || probe.channels != Some(3) {
        return rgba;
    }
    let mut doc = Document::from_rgba("place", width, height, &rgba);
    doc.source.set_working_profile(Some(icc.into()));
    if !pictura_codec::convert_document_with(
        &mut doc,
        &pictura_codec::Profile::srgb(),
        pictura_codec::ConversionOptions::default(),
    ) {
        return rgba;
    }
    pictura_render::planar::buffer_to_rgba_bytes(doc.composite.buffer())
}

/// Read and decode a raster through the shared import path.
pub(in crate::cxxqt_object) fn decode_image(
    path: &str,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Option<OpenedDocument> {
    decode_image_with_policy(path, Policy::Convert, gpu, progress)
}

pub(in crate::cxxqt_object) fn decode_image_with_policy(
    path: &str,
    policy: Policy,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Option<OpenedDocument> {
    decode_image_with_options(path, &open_options(policy), gpu, progress)
}

pub(in crate::cxxqt_object) fn decode_image_with_options(
    path: &str,
    options: &pictura_codec::OpenOptions,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Option<OpenedDocument> {
    decode_image_reporting(path, options, gpu, progress, &mut exr::Report::default())
}

fn decode_image_reporting(
    path: &str,
    options: &pictura_codec::OpenOptions,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
    report: &mut exr::Report,
) -> Option<OpenedDocument> {
    let name = Path::new(path)
        .file_stem()
        .map(|stem| stem.to_string_lossy().into_owned())
        .unwrap_or_default();
    progress(5, "Reading file");
    let bytes = super::super::helpers::safe_io::read_capped(
        path,
        super::super::helpers::safe_io::import_file_limit(),
    )?;
    // A raw file is a TIFF to the decoders below, which would open its
    // embedded preview as the photo.
    if pictura_codec::holds_raw_image(&bytes) {
        return None;
    }
    progress(25, "Decoding");
    let mut doc = if pictura_codec::is_jpeg2000(&bytes) {
        jpeg2000::open(&bytes, &name, options)?
    } else if pictura_codec::is_avif(&bytes) {
        jpeg2000::open_avif(&bytes, &name, options)?
    } else if pictura_codec::is_exr(&bytes) {
        exr::open(&bytes, path, &name, report)?
    } else if let Some(header) =
        pictura_codec::probe_image(&bytes, pictura_codec::ImageBudget::default())
            .ok()
            .filter(|header| {
                header.format == pictura_codec::ImageFormat::Tiff && header.bit_depth == 32
            })
    {
        super::hdr_merge::open_float_tiff(&bytes, header.width, header.height, &name)?
    } else {
        enum NativePixels {
            Pcx(pictura_codec::PcxNative),
            Iff(pictura_codec::IffNative),
        }
        let budget = pictura_codec::ImageBudget::default();
        let (rgba, width, height, native) = match pictura_codec::probe_image(&bytes, budget) {
            Ok(probe) if probe.format == pictura_codec::ImageFormat::Pcx => {
                let image = pictura_codec::decode_pcx(&bytes, budget).ok()?;
                (
                    image.rgba,
                    image.width,
                    image.height,
                    image.native.map(NativePixels::Pcx),
                )
            }
            Ok(probe) if probe.format == pictura_codec::ImageFormat::Iff => {
                let image = pictura_codec::decode_iff(&bytes, budget).ok()?;
                (
                    image.rgba,
                    image.width,
                    image.height,
                    image.native.map(NativePixels::Iff),
                )
            }
            _ => {
                let (rgba, width, height) = decode_import(&bytes)?;
                let (rgba, width, height) = super::super::helpers::automate_raster::orient(
                    rgba,
                    width,
                    height,
                    pictura_codec::raster_orientation(&bytes),
                );
                (rgba, width, height, None)
            }
        };
        let mut doc = Document::from_rgba(&name, width, height, &rgba);
        apply_raster_policy(&mut doc, &bytes, options);
        finalize_import(&mut doc, &rgba);
        if let Some(native) = native {
            let (mode, palette, samples, color_count) = match native {
                NativePixels::Pcx(pictura_codec::PcxNative::Indexed {
                    indices,
                    palette,
                    color_count,
                }) => (
                    ColorMode::Indexed,
                    Some(*palette),
                    indices,
                    Some(color_count),
                ),
                NativePixels::Pcx(pictura_codec::PcxNative::Grayscale { samples }) => {
                    (ColorMode::Grayscale, None, samples, None)
                }
                NativePixels::Iff(pictura_codec::IffNative::Indexed {
                    indices,
                    palette,
                    color_count,
                }) => (
                    ColorMode::Indexed,
                    Some(*palette),
                    indices,
                    Some(color_count),
                ),
            };
            let samples = Samples::U8(samples.into());
            let rect = PsdRect {
                top: 0,
                left: 0,
                bottom: height as i32,
                right: width as i32,
            };
            if let Some(layer) = doc.layers.last_mut() {
                layer.source_channels = Some(SourceChannels::new(
                    BitDepth::Eight,
                    rect,
                    vec![(0, samples.clone())],
                ));
            }
            doc.source.set_encoding(Some(mode), palette).ok()?;
            doc.source
                .set_native(
                    None,
                    Some(SourcePlanes {
                        depth: BitDepth::Eight,
                        width,
                        height,
                        samples,
                    }),
                )
                .ok()?;
            if mode == ColorMode::Indexed {
                pictura_codec::set_indexed_metadata(&mut doc, color_count, None);
            }
        }
        doc
    };
    progress(70, "Compositing");
    if let Some(section) = pictura_codec::raster_image_resources(&bytes) {
        doc.image_resources = section.into();
        pictura_codec::resolve_paths(&mut doc);
    }
    store_opened_composite(&mut doc, gpu);
    progress(90, "Preparing layers");
    let target = LayerTarget::for_opened(&doc, Some("0".to_string()));
    let history = history_for(&mut doc, &target, "Open");
    Some(OpenedDocument {
        preview: None,
        doc,
        history,
        target,
        path: OpenedPath::Set(Some(path.to_string())),
        source_format: if pictura_codec::is_jpeg2000(&bytes) {
            if bytes.starts_with(&[0xff, 0x4f]) {
                "j2k".to_string()
            } else {
                "jp2".to_string()
            }
        } else if pictura_codec::is_avif(&bytes) {
            "avif".to_string()
        } else if pictura_codec::is_exr(&bytes) {
            "exr".to_string()
        } else {
            format_for_path(path)
        },
        pdf_password: None,
        compatibility: NativeCompatibility::default(),
        exr_source: report.source.take(),
    })
}

/// Decode `path` for an in-place Revert without touching the view. A PDF uses
/// the stored password; a missing, corrupt, or unreadable file returns `None`.
pub(in crate::cxxqt_object) fn decode_for_revert(
    path: &str,
    pdf_password: Option<&str>,
    options: pictura_codec::OpenOptions,
    gpu: bool,
) -> Option<OpenedDocument> {
    // Route by content: Open As opens files whose extension is wrong, and a
    // misnamed PSD read as an image would come back flattened.
    let mut head = Vec::new();
    let file = std::fs::File::open(path).ok()?;
    std::io::Read::read_to_end(&mut std::io::Read::take(file, 1024), &mut head).ok()?;
    if head.starts_with(b"8BPS") {
        return decode_psd_options(path, options, gpu, &|_, _| {});
    }
    if pictura_codec::sniff_vector(&head) == Some(pictura_codec::VectorKind::Pdf) {
        return match decode_pdf(path, pdf_password.unwrap_or(""), options.policy, gpu) {
            PdfOpen::Ok(opened) => Some(*opened),
            PdfOpen::None | PdfOpen::Password | PdfOpen::WrongPassword => None,
        };
    }
    decode_image(path, gpu, &|_, _| {})
}

/// Read and embed `path` as a smart-object document.
pub(in crate::cxxqt_object) fn decode_smart_object(
    path: &str,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Option<OpenedDocument> {
    let name = Path::new(path)
        .file_stem()
        .map(|stem| stem.to_string_lossy().into_owned())
        .unwrap_or_default();
    progress(5, "Reading file");
    let bytes = std::fs::read(path).ok();
    progress(35, "Decoding");
    let mut doc = match bytes
        .as_deref()
        .and_then(|bytes| pictura_render::open_as_smart_object(&name, bytes))
    {
        Some(doc) => doc,
        None => {
            let (rgba, width, height) = bytes.as_deref().and_then(decode_import)?;
            let mut doc = Document::from_rgba(&name, width, height, &rgba);
            if !pictura_render::convert_to_smart_object(&mut doc, "0") {
                return None;
            }
            doc
        }
    };
    progress(70, "Compositing");
    store_opened_composite(&mut doc, gpu);
    progress(90, "Preparing layers");
    let target = LayerTarget::for_opened(&doc, Some("0".to_string()));
    let history = history_for(&mut doc, &target, "Open As Smart Object");
    Some(OpenedDocument {
        preview: None,
        doc,
        history,
        target,
        path: OpenedPath::Set(None),
        source_format: "psd".to_string(),
        pdf_password: None,
        compatibility: NativeCompatibility::default(),
        exr_source: None,
    })
}

pub(super) fn decode_pdf_psd(
    psd: &[u8],
    path: &str,
    password: &str,
    options: pictura_codec::OpenOptions,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Option<OpenedDocument> {
    progress(35, "Decoding");
    let mut doc = pictura_codec::read_psd_with_options(psd, &options).ok()?;
    progress(65, "Compositing");
    store_opened_composite(&mut doc, gpu);
    progress(90, "Preparing layers");
    let target = LayerTarget::for_opened(&doc, None);
    let history = history_for(&mut doc, &target, "Open");
    Some(OpenedDocument {
        preview: None,
        doc,
        history,
        target,
        path: OpenedPath::Set(Some(path.to_string())),
        source_format: "pdf".to_string(),
        pdf_password: (!password.is_empty()).then(|| password.to_string()),
        compatibility: NativeCompatibility::default(),
        exr_source: None,
    })
}

/// Probe a Photoshop PDF and decode its editing data. A decode failure reads as
/// `None`, so the caller falls back to the import dialog, as the synchronous
/// `pdf_open` did.
pub(in crate::cxxqt_object) fn decode_pdf(
    path: &str,
    password: &str,
    policy: Policy,
    gpu: bool,
) -> PdfOpen {
    let bytes = std::fs::read(path).unwrap_or_default();
    match pictura_codec::pdf::editing_psd(&bytes, password) {
        pictura_codec::pdf::EditingPsd::Psd(psd) => {
            match decode_pdf_psd(&psd, path, password, open_options(policy), gpu, &|_, _| {}) {
                Some(opened) => PdfOpen::Ok(Box::new(opened)),
                None => PdfOpen::None,
            }
        }
        pictura_codec::pdf::EditingPsd::Absent => PdfOpen::None,
        pictura_codec::pdf::EditingPsd::Locked if password.is_empty() => PdfOpen::Password,
        pictura_codec::pdf::EditingPsd::Locked => PdfOpen::WrongPassword,
    }
}

/// Render PDF page `page` (1-based) cropped to `area`.
pub(in crate::cxxqt_object) fn render_pdf_page(
    path: &str,
    password: &str,
    page: i32,
    area: &str,
    spec: &ImportSpec,
) -> Result<Imported, RasterError> {
    let numbers: Vec<f64> = area
        .split_whitespace()
        .filter_map(|token| token.parse().ok())
        .collect();
    let [x0, y0, x1, y1, view_height] = numbers[..] else {
        return Err(RasterError::Failed("bad page area".into()));
    };
    Ghostscript::locate().and_then(|gs| {
        let password = (!password.is_empty()).then_some(password);
        let size = (spec.width.max(1) as u32, spec.height.max(1) as u32);
        if spec.wants_native() {
            pdf_import::native::render_native_area(
                &gs,
                Path::new(path),
                password,
                page.max(1) as u32,
                PdfRect::new(x0, y0, x1, y1),
                view_height,
                size,
                spec.anti_alias,
                spec.color_mode(),
                spec.bit_depth(),
            )
            .map(Imported::Native)
        } else {
            pdf_import::render_area(
                &gs,
                Path::new(path),
                password,
                page.max(1) as u32,
                PdfRect::new(x0, y0, x1, y1),
                view_height,
                size,
                spec.anti_alias,
            )
            .map(Imported::Rgba)
        }
    })
}

/// Render embedded PDF image `index` at its native size.
pub(in crate::cxxqt_object) fn render_pdf_image(
    path: &str,
    password: &str,
    index: i32,
    spec: &ImportSpec,
) -> Result<Imported, RasterError> {
    let bytes = std::fs::read(path).map_err(|e| RasterError::Failed(e.to_string()))?;
    let found = PdfImages::read(&bytes, password)
        .ok_or_else(|| RasterError::Failed("no readable images".into()))?;
    Ghostscript::locate().and_then(|gs| {
        if spec.wants_native() {
            found
                .render_native(
                    &gs,
                    index.max(0) as usize,
                    spec.color_mode(),
                    spec.bit_depth(),
                )
                .map(Imported::Native)
        } else {
            found
                .render(&gs, index.max(0) as usize, None)
                .map(Imported::Rgba)
        }
    })
}

/// Rasterize an EPS's bounding box.
pub(in crate::cxxqt_object) fn render_eps(
    path: &str,
    spec: &ImportSpec,
) -> Result<Imported, RasterError> {
    Ghostscript::locate().and_then(|gs| {
        let bounds = std::fs::read(path)
            .ok()
            .as_deref()
            .and_then(eps::bounding_box)
            .ok_or_else(|| RasterError::Failed("no bounding box".into()))?;
        let size = (spec.width.max(1) as u32, spec.height.max(1) as u32);
        if spec.wants_native() {
            eps::render_native_eps(
                &gs,
                Path::new(path),
                bounds,
                size,
                spec.anti_alias,
                spec.color_mode(),
                spec.bit_depth(),
            )
            .map(Imported::Native)
        } else {
            eps::render_eps(&gs, Path::new(path), bounds, size, spec.anti_alias).map(Imported::Rgba)
        }
    })
}

/// Build the untitled document an import's raster becomes.
pub(in crate::cxxqt_object) fn imported_document(
    raster: &Raster,
    spec: &ImportSpec,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Option<OpenedDocument> {
    progress(80, "Preparing layers");
    let mut doc = Document::from_rgba(&spec.name, raster.width, raster.height, &raster.rgba);
    if let Some(layer) = doc.layers.last_mut() {
        layer.name = "Layer 1".to_string();
    }
    pictura_codec::set_document_resolution(
        &mut doc,
        Resolution {
            ppi: if spec.ppi > 0.0 { spec.ppi } else { 72.0 },
            per_cm: spec.per_cm,
        },
    );
    let mode = match spec.mode.as_str() {
        "grayscale" => ColorMode::Grayscale,
        "cmyk" => ColorMode::Cmyk,
        "lab" => ColorMode::Lab,
        _ => ColorMode::Rgb,
    };
    if mode != ColorMode::Rgb {
        pictura_render::convert_mode(&mut doc, mode).ok()?;
    }
    if spec.depth == 16 {
        pictura_render::convert_bit_depth(&mut doc, BitDepth::Sixteen).ok()?;
    }
    progress(90, "Compositing");
    store_opened_composite(&mut doc, gpu);
    progress(95, "Preparing layers");
    let target = LayerTarget::for_opened(&doc, Some("0".to_string()));
    let history = history_for(&mut doc, &target, "Open");
    Some(OpenedDocument {
        preview: None,
        doc,
        history,
        target,
        path: OpenedPath::Set(None),
        source_format: "psd".to_string(),
        pdf_password: None,
        compatibility: NativeCompatibility::default(),
        exr_source: None,
    })
}

/// Build the untitled document a native render becomes: the working RGB8
/// display plus the retained native samples.
pub(in crate::cxxqt_object) fn imported_native_document(
    native: &NativeRender,
    spec: &ImportSpec,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Option<OpenedDocument> {
    progress(80, "Preparing layers");
    let (width, height) = (native.width, native.height);
    let plane = width as usize * height as usize;
    if plane == 0 || native.display.len() < plane * 3 || native.alpha.len() < plane {
        return None;
    }
    let mut rgba = vec![0u8; plane * 4];
    for i in 0..plane {
        rgba[i * 4] = native.display[i];
        rgba[i * 4 + 1] = native.display[plane + i];
        rgba[i * 4 + 2] = native.display[2 * plane + i];
        rgba[i * 4 + 3] = native.alpha[i];
    }
    let mut doc = Document::from_rgba(&spec.name, width, height, &rgba);
    if let Some(layer) = doc.layers.last_mut() {
        layer.name = "Layer 1".to_string();
    }
    pictura_codec::set_document_resolution(
        &mut doc,
        Resolution {
            ppi: if spec.ppi > 0.0 { spec.ppi } else { 72.0 },
            per_cm: spec.per_cm,
        },
    );
    doc.source
        .set_encoding(
            (native.mode == ColorMode::Cmyk).then_some(ColorMode::Cmyk),
            doc.source.palette(),
        )
        .expect("valid source encoding");
    doc.source
        .set_native(
            (native.depth == BitDepth::Sixteen).then_some(BitDepth::Sixteen),
            Some(SourcePlanes {
                depth: native.depth,
                width,
                height,
                samples: native.samples.clone(),
            }),
        )
        .expect("valid native source");
    let colours = native.mode.color_channels() as usize;
    let mut planes: Vec<(i16, Samples)> = Vec::with_capacity(colours + 1);
    for c in 0..colours {
        let start = c * plane;
        let end = start + plane;
        planes.push((c as i16, native.samples.slice(start..end)?));
    }
    let alpha = if native.depth == BitDepth::Sixteen {
        Samples::U16(
            native
                .alpha
                .iter()
                .map(|&a| u16::from(a) * 257)
                .collect::<Vec<_>>()
                .into(),
        )
    } else {
        Samples::U8(native.alpha.clone().into())
    };
    planes.push((-1, alpha));
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: height as i32,
        right: width as i32,
    };
    if let Some(layer) = doc.layers.last_mut() {
        layer.source_channels = Some(SourceChannels::new(native.depth, rect, planes));
    }
    let target = spec.color_mode();
    if target == ColorMode::Grayscale || target == ColorMode::Lab {
        pictura_render::convert_mode(&mut doc, target).ok()?;
    }
    progress(90, "Compositing");
    let _ = DocumentComposite::new(&mut doc).refresh(pictura_render::CompositeScope::Full, gpu);
    progress(95, "Preparing layers");
    let target = LayerTarget::for_opened(&doc, Some("0".to_string()));
    let history = history_for(&mut doc, &target, "Open");
    Some(OpenedDocument {
        preview: None,
        doc,
        history,
        target,
        path: OpenedPath::Set(None),
        source_format: "psd".to_string(),
        pdf_password: None,
        compatibility: NativeCompatibility::default(),
        exr_source: None,
    })
}

pub(super) fn warnings_list(warnings: Vec<String>) -> QStringList {
    let mut list = QStringList::default();
    for warning in warnings {
        list.append(QString::from(warning.as_str()));
    }
    list
}

impl PictureViewRust {
    /// Start an open request and return its id. A result from an earlier
    /// request is stale and must not install.
    pub(in crate::cxxqt_object) fn begin_open_request(&mut self) -> u64 {
        self.opening.begin()
    }
}

/// Apply a result unless the view was cancelled or the request is stale. True
/// when it was applied.
pub(super) fn apply_if_current(
    rust: &mut PictureViewRust,
    request: u64,
    result: Option<OpenedDocument>,
) -> bool {
    if rust.opening.cancelled() || request != rust.opening.request() {
        return false;
    }
    if let Some(opened) = result {
        apply_opened(rust, opened);
    }
    true
}

/// Queue the worker's result onto the GUI thread. A cancelled or destroyed
/// view drops it.
pub(super) fn finish_on_gui(
    qt_thread: CxxQtThread<PictureView>,
    request: u64,
    result: Option<OpenedDocument>,
    status: String,
    warnings: Vec<String>,
) {
    finish_open(qt_thread, request, (result, status, warnings), None);
}

type OpenResult = (Option<OpenedDocument>, String, Vec<String>);

fn finish_open(
    qt_thread: CxxQtThread<PictureView>,
    request: u64,
    (result, status, warnings): OpenResult,
    native: Option<(ErrorCode, bool)>,
) {
    qt_thread
        .queue(move |mut view| {
            {
                let mut rust = view.as_mut().rust_mut();
                if !apply_if_current(&mut rust, request, result) {
                    return;
                }
            }
            view.as_mut().session_cancelled();
            let (code, memory_refused) = native.unwrap_or((ErrorCode::Ok, false));
            if native.is_some() {
                OPEN_REFUSED_FOR_MEMORY.store(memory_refused, Ordering::Relaxed);
            }
            view.open_finished(
                QString::from(status.as_str()),
                warnings_list(warnings),
                code.status().raw(),
                memory_refused,
            );
        })
        .ok();
}

pub(super) fn delay(ms: u64) {
    if ms > 0 {
        std::thread::sleep(Duration::from_millis(ms));
    }
}

pub(super) fn error_status(error: &RasterError) -> String {
    format!("error:{error}")
}

pub(super) fn start(
    view: &mut Pin<&mut PictureView>,
    work: impl FnOnce(&dyn Fn(u8, &str)) -> (Option<OpenedDocument>, String, Vec<String>)
        + Send
        + 'static,
) {
    start_with_status(view, move |progress| (work(progress), None));
}

fn start_with_status(
    view: &mut Pin<&mut PictureView>,
    work: impl FnOnce(&dyn Fn(u8, &str)) -> (OpenResult, Option<(ErrorCode, bool)>) + Send + 'static,
) {
    let request = view.as_mut().rust_mut().begin_open_request();
    let delay_ms = view.rust().injection.open_delay();
    let qt_thread = view.as_ref().get_ref().qt_thread();
    let progress_thread = qt_thread.clone();
    let progress = move |percent: u8, phase: &str| {
        let phase = phase.to_string();
        progress_thread
            .queue(move |view| {
                if !view.rust().opening.cancelled() && view.rust().opening.request() == request {
                    view.open_progress(i32::from(percent), QString::from(phase.as_str()));
                }
            })
            .ok();
    };
    let failure_thread = qt_thread.clone();
    let worker = std::thread::Builder::new()
        .name(crate::worker_threads::OPEN.into())
        .spawn(move || {
            let (result, status) = work(&progress);
            delay(delay_ms);
            finish_open(qt_thread, request, result, status);
        });
    if worker.is_err() {
        finish_open(
            failure_thread,
            request,
            (
                None,
                "error:could not start the open worker".to_owned(),
                Vec::new(),
            ),
            Some((ErrorCode::Host, false)),
        );
    }
}

pub fn open_psd_start(mut view: Pin<&mut PictureView>, path: &QString, panic_for_test: bool) {
    let path = path.to_string();
    let (options, gpu) = {
        let mut rust = view.as_mut().rust_mut();
        let answer = rust.colors.take_override();
        (view_open_options(&rust, answer), rust.gpu_compute)
    };
    let budget = open_budget();
    start_with_status(&mut view, move |progress| {
        let mut memory_refused = false;
        // The worker owns the decode stage. It only publishes a fully prepared document.
        let opened = guard(AssertUnwindSafe(|| {
            let document =
                decode_native(&path, options, budget, gpu, progress, &mut memory_refused)?;
            if panic_for_test {
                panic!("injected native open panic");
            }
            Ok(document)
        }));
        let (document, status, code) = match opened {
            Ok(opened) => (Some(opened), "ok".to_owned(), ErrorCode::Ok),
            Err(error) if memory_refused => (None, "error:memory".to_owned(), error.code()),
            Err(error) => (None, format!("error:{}", error.detail()), error.code()),
        };
        ((document, status, Vec::new()), Some((code, memory_refused)))
    });
}

pub fn open_image_start(mut view: Pin<&mut PictureView>, path: &QString) {
    let path = path.to_string();
    let (options, gpu) = {
        let mut rust = view.as_mut().rust_mut();
        let answer = rust.colors.take_override();
        (view_open_options(&rust, answer), rust.gpu_compute)
    };
    start(&mut view, move |progress| {
        let mut report = exr::Report::default();
        let opened = decode_image_reporting(&path, &options, gpu, progress, &mut report);
        let status = match (&opened, report.refusal) {
            (Some(_), _) => "ok".to_string(),
            (None, Some(reason)) => format!("error:{reason}"),
            (None, None) => "error".to_string(),
        };
        (opened, status, Vec::new())
    });
}

pub fn open_smart_object_start(mut view: Pin<&mut PictureView>, path: &QString) {
    let path = path.to_string();
    let gpu = view.rust().gpu_compute;
    start(&mut view, move |progress| {
        match decode_smart_object(&path, gpu, progress) {
            Some(opened) => (Some(opened), "ok".to_string(), Vec::new()),
            None => (None, "error".to_string(), Vec::new()),
        }
    });
}

pub fn open_pdf_start(mut view: Pin<&mut PictureView>, path: &QString, password: &QString) {
    let path = path.to_string();
    let password = password.to_string();
    let options = view_open_options(view.rust(), None);
    let gpu = view.rust().gpu_compute;
    let request = view.as_mut().rust_mut().begin_open_request();
    let delay_ms = view.rust().injection.open_delay();
    let qt_thread = view.as_ref().get_ref().qt_thread();
    let detected = qt_thread.clone();
    let progress_thread = qt_thread.clone();
    let progress = move |percent: u8, phase: &str| {
        let phase = phase.to_string();
        progress_thread
            .queue(move |view| {
                if !view.rust().opening.cancelled() {
                    view.open_progress(i32::from(percent), QString::from(phase.as_str()));
                }
            })
            .ok();
    };
    std::thread::spawn(move || {
        progress(5, "Reading file");
        let bytes = std::fs::read(&path).unwrap_or_default();
        progress(15, "Checking PDF");
        match pictura_codec::pdf::editing_psd(&bytes, &password) {
            pictura_codec::pdf::EditingPsd::Psd(psd) => {
                detected
                    .queue(|view| {
                        if !view.rust().opening.cancelled() {
                            view.open_detected();
                        }
                    })
                    .ok();
                let opened = decode_pdf_psd(&psd, &path, &password, options, gpu, &progress);
                let status = if opened.is_some() {
                    "ok".to_string()
                } else {
                    "none".to_string()
                };
                delay(delay_ms);
                finish_on_gui(qt_thread, request, opened, status, Vec::new());
            }
            pictura_codec::pdf::EditingPsd::Absent => {
                delay(delay_ms);
                finish_on_gui(qt_thread, request, None, "none".to_string(), Vec::new());
            }
            pictura_codec::pdf::EditingPsd::Locked if password.is_empty() => {
                delay(delay_ms);
                finish_on_gui(qt_thread, request, None, "password".to_string(), Vec::new());
            }
            pictura_codec::pdf::EditingPsd::Locked => {
                delay(delay_ms);
                finish_on_gui(
                    qt_thread,
                    request,
                    None,
                    "wrongpassword".to_string(),
                    Vec::new(),
                );
            }
        }
    });
}

/// Turn one import render into the result the open worker reports.
fn finish_import(
    rendered: Imported,
    spec: &ImportSpec,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> (Option<OpenedDocument>, String, Vec<String>) {
    match rendered {
        Imported::Rgba(rendered) => {
            let warnings = rendered.warnings.clone();
            match imported_document(&rendered.raster, spec, gpu, progress) {
                Some(opened) => (Some(opened), "ok".to_string(), warnings),
                None => (
                    None,
                    "error:the image could not be converted".to_string(),
                    Vec::new(),
                ),
            }
        }
        Imported::Native(native) => {
            let warnings = native.warnings.clone();
            match imported_native_document(&native, spec, gpu, progress) {
                Some(opened) => (Some(opened), "ok".to_string(), warnings),
                None => (
                    None,
                    "error:the image could not be converted".to_string(),
                    Vec::new(),
                ),
            }
        }
    }
}

pub fn open_pdf_page_start(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    password: &QString,
    page: i32,
    area: &QString,
    target: &ImportTarget,
) {
    let path = path.to_string();
    let password = password.to_string();
    let area = area.to_string();
    let spec = ImportSpec::from_target(target);
    let gpu = view.rust().gpu_compute;
    start(&mut view, move |progress| {
        progress(10, "Rendering page");
        match render_pdf_page(&path, &password, page, &area, &spec) {
            Ok(rendered) => finish_import(rendered, &spec, gpu, progress),
            Err(error) => (None, error_status(&error), Vec::new()),
        }
    });
}

pub fn open_pdf_image_start(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    password: &QString,
    index: i32,
    target: &ImportTarget,
) {
    let path = path.to_string();
    let password = password.to_string();
    let spec = ImportSpec::from_target(target);
    let gpu = view.rust().gpu_compute;
    start(&mut view, move |progress| {
        progress(10, "Rendering image");
        match render_pdf_image(&path, &password, index, &spec) {
            Ok(rendered) => finish_import(rendered, &spec, gpu, progress),
            Err(error) => (None, error_status(&error), Vec::new()),
        }
    });
}

pub fn open_eps_start(mut view: Pin<&mut PictureView>, path: &QString, target: &ImportTarget) {
    let path = path.to_string();
    let spec = ImportSpec::from_target(target);
    let gpu = view.rust().gpu_compute;
    start(&mut view, move |progress| {
        progress(10, "Rendering EPS");
        match render_eps(&path, &spec) {
            Ok(rendered) => finish_import(rendered, &spec, gpu, progress),
            Err(error) => (None, error_status(&error), Vec::new()),
        }
    });
}

pub fn open_cancel(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().opening.set_cancelled(true);
}

pub fn open_set_delay(mut view: Pin<&mut PictureView>, ms: u64) {
    view.as_mut().rust_mut().injection.set_open_delay(ms);
}

#[cfg(test)]
mod tests;
