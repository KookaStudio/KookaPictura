//! Build an unpublished contact-sheet page from decoded RGB sources.

use pictura_codec::{set_document_resolution, Resolution};
use pictura_core::{BitDepth, ColorMode, Document, TypeSpec};
use pictura_render::SheetGrid;

pub(super) struct ContactSheetPage {
    document: Document,
    grid: SheetGrid,
    rotate: bool,
    caption: Option<(String, f64)>,
    next: u32,
}

impl ContactSheetPage {
    /// Callers must admit memory for the page and its layers before construction.
    pub(super) fn new(
        grid: SheetGrid,
        ppi: f64,
        rotate: bool,
        caption: Option<(String, f64)>,
    ) -> Result<Self, &'static str> {
        if grid.cell(0).is_none()
            || !ppi.is_finite()
            || ppi <= 0.0
            || ppi > f64::from(u32::MAX) / 65536.0
            || grid.width.fract() != 0.0
            || grid.height.fract() != 0.0
            || grid.width > f64::from(i32::MAX)
            || grid.height > f64::from(i32::MAX)
            || caption.as_ref().is_some_and(|(_, size)| {
                !size.is_finite() || *size <= 0.0 || grid.caption_height <= 0.0
            })
        {
            return Err("invalid contact-sheet geometry");
        }
        let width = grid.width as u32;
        let height = grid.height as u32;
        let size = (width as usize)
            .checked_mul(height as usize)
            .and_then(|n| n.checked_mul(4))
            .ok_or("contact sheet is too large")?;
        let mut document = Document::new(width, height, ColorMode::Rgb, BitDepth::Eight);
        let white = vec![255; size];
        if pictura_render::add_raster_layer_from_rgba(
            &mut document,
            "Background",
            width,
            height,
            &white,
        )
        .is_empty()
        {
            return Err("could not create contact-sheet background");
        }
        set_document_resolution(&mut document, Resolution { ppi, per_cm: false });
        Ok(Self {
            document,
            grid,
            rotate,
            caption,
            next: 0,
        })
    }

    /// Adds one decoded straight-RGBA source. The caller retains responsibility
    /// for decoding, cancellation and keeping the page unpublished on error.
    pub(super) fn add(
        &mut self,
        name: &str,
        width: u32,
        height: u32,
        rgba: &[u8],
    ) -> Result<(), &'static str> {
        let bytes = (width as usize)
            .checked_mul(height as usize)
            .and_then(|n| n.checked_mul(4))
            .ok_or("source is too large")?;
        if width == 0 || height == 0 || rgba.len() != bytes {
            return Err("invalid source pixels");
        }
        let cell = self
            .grid
            .cell(self.next)
            .ok_or("contact-sheet page is full or invalid")?;
        let left = cell.x.round() as i32;
        let top = cell.y.round() as i32;
        let right = (cell.x + cell.width).round() as i32;
        let bottom = (cell.y + cell.height).round() as i32;
        let cell_width = right
            .checked_sub(left)
            .filter(|n| *n > 0)
            .ok_or("empty contact-sheet cell")? as u32;
        let cell_height = bottom
            .checked_sub(top)
            .filter(|n| *n > 0)
            .ok_or("empty contact-sheet cell")? as u32;
        let caption_height = self.grid.caption_height.ceil() as u32;
        let image_height = cell_height
            .checked_sub(caption_height)
            .filter(|n| *n > 0)
            .ok_or("caption leaves no image area")?;
        let local = SheetGrid {
            width: f64::from(cell_width),
            height: f64::from(image_height),
            columns: 1,
            rows: 1,
            horizontal_gap: 0.0,
            vertical_gap: 0.0,
            caption_height: 0.0,
            down_first: false,
        };
        let (rect, rotated) = local
            .thumbnail(0, width, height, self.rotate)
            .ok_or("invalid contact-sheet thumbnail")?;
        let out_width = (rect.width.round().max(1.0) as u32).min(cell_width);
        let out_height = (rect.height.round().max(1.0) as u32).min(image_height);
        let x = left + ((cell_width - out_width) / 2) as i32;
        let y = top + ((image_height - out_height) / 2) as i32;
        let size = (out_width as usize)
            .checked_mul(out_height as usize)
            .and_then(|n| n.checked_mul(4))
            .ok_or("thumbnail is too large")?;
        let mut thumbnail = vec![0; size];
        let (oriented_width, oriented_height) = if rotated {
            (height, width)
        } else {
            (width, height)
        };
        for y in 0..out_height {
            for x in 0..out_width {
                let ox = u64::from(x) * u64::from(oriented_width) / u64::from(out_width);
                let oy = u64::from(y) * u64::from(oriented_height) / u64::from(out_height);
                let (sx, sy) = if rotated {
                    (oy as u32, height - 1 - ox as u32)
                } else {
                    (ox as u32, oy as u32)
                };
                let src = (sy as usize * width as usize + sx as usize) * 4;
                let dst = (y as usize * out_width as usize + x as usize) * 4;
                thumbnail[dst..dst + 4].copy_from_slice(&rgba[src..src + 4]);
            }
        }
        let path = pictura_render::add_raster_layer_from_rgba(
            &mut self.document,
            name,
            out_width,
            out_height,
            &thumbnail,
        );
        if path.is_empty() || !pictura_render::translate_layer_path(&mut self.document, &path, x, y)
        {
            return Err("could not place thumbnail");
        }
        if let Some((font, size)) = &self.caption {
            let cell = self.grid.cell(self.next).ok_or("invalid caption cell")?;
            let mut spec = TypeSpec::new(name, font, *size);
            spec.origin = (cell.x, cell.y + cell.height - self.grid.caption_height);
            spec.box_bounds = Some([0.0, 0.0, cell.width, self.grid.caption_height]);
            if pictura_render::add_type_layer(&mut self.document, &path, &spec).is_empty() {
                return Err("could not create caption");
            }
        }
        self.next += 1;
        Ok(())
    }

    pub(super) fn finish(
        mut self,
        mode: ColorMode,
        flatten: bool,
        cmyk_profile: Option<&pictura_codec::Profile>,
        gray_profile: Option<&pictura_codec::Profile>,
        conversion: pictura_codec::ConversionOptions,
    ) -> Result<Document, &'static str> {
        if self.next == 0 {
            return Err("contact-sheet page is empty");
        }
        if flatten {
            pictura_render::flatten(&mut self.document)
                .map_err(|_| "could not flatten contact sheet")?;
        }
        if mode != ColorMode::Rgb {
            if !matches!(
                mode,
                ColorMode::Grayscale | ColorMode::Cmyk | ColorMode::Lab
            ) {
                return Err("unsupported contact-sheet mode");
            }
            pictura_render::convert_mode_with_profiles(
                &mut self.document,
                mode,
                cmyk_profile,
                gray_profile,
                conversion,
            )
            .map_err(|_| "could not convert contact-sheet mode")?;
        }
        pictura_render::DocumentComposite::new(&mut self.document)
            .refresh(pictura_render::CompositeScope::Full, false);
        Ok(self.document)
    }
}

/// Reuse the normal stack-import decode and colour policy for one folder entry.
/// The caller checks cancellation between calls and reports any error.
pub(super) struct DecodedSource {
    name: String,
    pixels: SourcePixels,
}

enum SourcePixels {
    Admitted(super::helpers::automate_raster::DecodedRaster),
    #[cfg(test)]
    Fixture(Vec<u8>),
}

impl DecodedSource {
    fn size_and_pixels(&self) -> (u32, u32, &[u8]) {
        match &self.pixels {
            SourcePixels::Admitted(image) => (image.width, image.height, &image.rgba),
            #[cfg(test)]
            SourcePixels::Fixture(rgba) => (1, 1, rgba),
        }
    }
}

fn decode_source(path: &str, policy: pictura_codec::Policy) -> Result<DecodedSource, String> {
    let source = std::path::Path::new(path);
    let name = source
        .file_name()
        .and_then(|name| name.to_str())
        .filter(|name| !name.is_empty())
        .ok_or("Invalid contact-sheet filename.")?;
    let extension = source
        .extension()
        .and_then(|s| s.to_str())
        .unwrap_or_default();
    if !["png", "jpg", "jpeg", "jpe"]
        .iter()
        .any(|e| extension.eq_ignore_ascii_case(e))
    {
        return Err("Contact sheets currently accept PNG and JPEG files only.".into());
    }
    let decoded = super::helpers::automate_raster::decode_with_profile_policy(
        source,
        policy != pictura_codec::Policy::Off,
    )
    .map_err(|error| format!("{}: {error}", source.display()))?;
    Ok(DecodedSource {
        name: name.to_owned(),
        pixels: SourcePixels::Admitted(decoded),
    })
}

#[cfg(test)]
fn decode_psd_fixture(
    path: &str,
    policy: pictura_codec::Policy,
) -> Result<(String, u32, u32, Vec<u8>), &'static str> {
    let bytes =
        super::helpers::safe_io::read_capped(path, super::helpers::safe_io::import_file_limit())
            .ok_or("could not read PSD fixture")?;
    let document =
        pictura_codec::read_psd_with(&bytes, policy).map_err(|_| "could not decode PSD fixture")?;
    let composite = super::helpers_composite::current_buffer(&document, false);
    let srgb = if policy == pictura_codec::Policy::Off {
        std::borrow::Cow::Borrowed(&composite)
    } else {
        pictura_codec::buffer_to_srgb(&document, &composite)
    };
    Ok((
        path.to_owned(),
        document.width,
        document.height,
        super::helpers_composite::buffer_to_rgba_bytes(&srgb),
    ))
}

/// Prepared inputs are consumed one at a time; all pages remain private until
/// this function succeeds. The loader must perform its own admission before it
/// allocates an input, and `admit_page` must include already prepared pages.
pub(super) struct ContactSheetSettings {
    pub grid: SheetGrid,
    pub ppi: f64,
    pub rotate: bool,
    pub caption: Option<(String, f64)>,
    pub mode: ColorMode,
    pub flatten: bool,
    pub working_cmyk: Vec<u8>,
    pub working_gray: Vec<u8>,
    pub conversion: pictura_codec::ConversionOptions,
}

pub(super) fn build_pages(
    count: usize,
    settings: &ContactSheetSettings,
    cancelled: &std::sync::atomic::AtomicBool,
    mut admit_page: impl FnMut(usize) -> bool,
    mut load: impl FnMut(usize) -> Result<DecodedSource, String>,
) -> Result<Vec<Document>, String> {
    use std::sync::atomic::Ordering;
    if count == 0 {
        return Err("no contact-sheet sources".into());
    }
    let capacity = settings
        .grid
        .columns
        .checked_mul(settings.grid.rows)
        .filter(|n| *n > 0)
        .ok_or("invalid contact-sheet grid")? as usize;
    let profile = pictura_codec::Profile::from_icc(&settings.working_cmyk).ok();
    let gray = pictura_codec::Profile::from_icc(&settings.working_gray).ok();
    let mut pages = Vec::new();
    let mut index = 0;
    while index < count {
        if cancelled.load(Ordering::Acquire) {
            return Err("contact sheet cancelled".into());
        }
        if !admit_page(pages.len()) {
            return Err("insufficient memory for contact sheet".into());
        }
        let mut page = ContactSheetPage::new(
            settings.grid,
            settings.ppi,
            settings.rotate,
            settings.caption.clone(),
        )?;
        let end = index.saturating_add(capacity).min(count);
        while index < end {
            if cancelled.load(Ordering::Acquire) {
                return Err("contact sheet cancelled".into());
            }
            let source = load(index)?;
            if cancelled.load(Ordering::Acquire) {
                return Err("contact sheet cancelled".into());
            }
            let (width, height, rgba) = source.size_and_pixels();
            page.add(&source.name, width, height, rgba)?;
            index += 1;
        }
        pages.push(page.finish(
            settings.mode,
            settings.flatten,
            profile.as_ref(),
            gray.as_ref(),
            settings.conversion,
        )?);
    }
    if cancelled.load(Ordering::Acquire) {
        return Err("contact sheet cancelled".into());
    }
    Ok(pages)
}

/// Install a completed page into a new, unpublished view. The caller creates
/// every view first and only adds them to the window after all installs succeed.
pub(super) fn install_page(
    view: std::pin::Pin<&mut super::qobject::PictureView>,
    document: Document,
) {
    install_generated_page(view, document, "Contact Sheet");
}

pub(in crate::cxxqt_object) fn install_generated_page(
    mut view: std::pin::Pin<&mut super::qobject::PictureView>,
    mut document: Document,
    label: &'static str,
) {
    use cxx_qt::CxxQtType;
    let mut target = crate::layer_target::LayerTarget::default();
    if !document.layers.is_empty() {
        target.select_only(&(document.layers.len() - 1).to_string());
    }
    let mut history = crate::history::History::default();
    history.capture_live(&mut document, &None, &target, label);
    let mut rust = view.as_mut().rust_mut();
    rust.replace_document(Some(document), history, target, None);
    rust.path = None;
    rust.session.saved_id = None;
    rust.session.dirty = true;
}

#[cfg(test)]
mod tests {
    use super::*;

    fn fixture_source(name: String, rgba: Vec<u8>) -> DecodedSource {
        DecodedSource {
            name,
            pixels: SourcePixels::Fixture(rgba),
        }
    }

    fn grid() -> SheetGrid {
        SheetGrid {
            width: 8.0,
            height: 4.0,
            columns: 2,
            rows: 1,
            horizontal_gap: 0.0,
            vertical_gap: 0.0,
            caption_height: 0.0,
            down_first: false,
        }
    }

    #[test]
    fn psd_source_uses_profiled_display_and_keeps_layerless_composite() {
        let rgba = [190, 75, 35, 255, 35, 140, 200, 255];
        let mut layered = Document::from_rgba("fixture", 2, 1, &rgba);
        pictura_codec::embed_document_icc(
            &mut layered,
            &pictura_codec::Profile::adobe_rgb().to_icc(),
        );
        let mut flat = Document::new(2, 1, ColorMode::Rgb, BitDepth::Eight);
        flat.composite
            .edit_data(|data| data.copy_from_slice(&[190, 35, 75, 140, 35, 200]))
            .unwrap();
        for (name, doc, profiled) in [("profiled", layered, true), ("flat", flat, false)] {
            let path = std::env::temp_dir()
                .join(format!("pictura-contact-{}-{name}.psd", std::process::id()));
            let bytes = pictura_codec::write_psd(&pictura_render::save_view(&doc)).unwrap();
            std::fs::write(&path, &bytes).unwrap();
            let reopened =
                pictura_codec::read_psd_with(&bytes, pictura_codec::Policy::Preserve).unwrap();
            if !profiled {
                assert!(reopened.layers.is_empty());
            }
            let source = super::super::helpers_composite::current_buffer(&reopened, false);
            let raw = super::super::helpers_composite::buffer_to_rgba_bytes(&source);
            let expected = super::super::helpers_composite::buffer_to_rgba_bytes(
                &pictura_codec::buffer_to_srgb(&reopened, &source),
            );
            if profiled {
                assert_ne!(expected, raw, "fixture must exercise conversion");
            }
            let (_, width, height, actual) =
                decode_psd_fixture(path.to_str().unwrap(), pictura_codec::Policy::Preserve)
                    .unwrap();
            assert_eq!((width, height), (2, 1));
            assert_eq!(actual, expected);
            let (_, _, _, off) =
                decode_psd_fixture(path.to_str().unwrap(), pictura_codec::Policy::Off).unwrap();
            assert_eq!(off, raw);
            assert!(
                decode_source(path.to_str().unwrap(), pictura_codec::Policy::Preserve).is_err()
            );
            std::fs::remove_file(path).unwrap();
        }
    }

    #[test]
    fn creates_unpublished_layered_and_flattened_pages() {
        let make = |flat| {
            let mut page = ContactSheetPage::new(grid(), 144.0, false, None).unwrap();
            page.add("red", 1, 1, &[255, 0, 0, 255]).unwrap();
            page.add("blue", 1, 1, &[0, 0, 255, 255]).unwrap();
            assert!(page.add("extra", 1, 1, &[0; 4]).is_err());
            page.finish(ColorMode::Rgb, flat, None, None, Default::default())
                .unwrap()
        };
        let layered = make(false);
        let flat = make(true);
        assert_eq!(layered.layers.len(), 3);
        assert_eq!(flat.layers.len(), 1);
        assert_eq!(
            pictura_render::composite_rgba(&layered).data,
            pictura_render::composite_rgba(&flat).data
        );
        assert_eq!(
            pictura_codec::document_resolution(&layered).unwrap().ppi,
            144.0
        );
    }

    #[test]
    fn odd_width_cells_do_not_overlap_or_clip() {
        let geometry = SheetGrid {
            width: 3.0,
            height: 2.0,
            columns: 2,
            rows: 1,
            horizontal_gap: 0.0,
            vertical_gap: 0.0,
            caption_height: 0.0,
            down_first: false,
        };
        let mut page = ContactSheetPage::new(geometry, 72.0, false, None).unwrap();
        page.add("red", 1, 1, &[255, 0, 0, 255]).unwrap();
        page.add("blue", 1, 1, &[0, 0, 255, 255]).unwrap();
        let doc = page
            .finish(ColorMode::Rgb, false, None, None, Default::default())
            .unwrap();
        let red = &doc.layers[1].rect;
        let blue = &doc.layers[2].rect;
        assert_eq!((red.left, red.right), (0, 2));
        assert_eq!((blue.left, blue.right), (2, 3));
        let image = pictura_render::composite_rgba(&doc);
        let rgba = super::super::helpers_composite::buffer_to_rgba_bytes(&image);
        assert_eq!(&rgba[0..4], &[255, 0, 0, 255]);
        assert_eq!(&rgba[8..12], &[0, 0, 255, 255]);
    }

    #[test]
    fn pagination_and_failure_keep_pages_private() {
        use std::sync::atomic::{AtomicBool, Ordering};
        let cancelled = AtomicBool::new(false);
        let settings = ContactSheetSettings {
            grid: grid(),
            ppi: 72.0,
            rotate: false,
            caption: None,
            mode: ColorMode::Rgb,
            flatten: false,
            working_cmyk: Vec::new(),
            working_gray: Vec::new(),
            conversion: Default::default(),
        };
        let result = build_pages(
            3,
            &settings,
            &cancelled,
            |_| true,
            |i| {
                Ok(fixture_source(
                    format!("image-{i}"),
                    vec![i as u8, 0, 0, 255],
                ))
            },
        )
        .unwrap();
        assert_eq!(result.len(), 2);
        assert_eq!(result[0].layers.len(), 3);
        assert_eq!(result[1].layers.len(), 2);
        let failure = build_pages(
            3,
            &settings,
            &cancelled,
            |_| true,
            |i| {
                if i == 2 {
                    Err("decode error".into())
                } else {
                    Ok(fixture_source(String::from("image"), vec![0; 4]))
                }
            },
        );
        assert!(failure.is_err());
        let result = build_pages(
            3,
            &settings,
            &cancelled,
            |_| true,
            |i| {
                if i == 2 {
                    cancelled.store(true, Ordering::Release);
                }
                Ok(fixture_source(String::from("image"), vec![0; 4]))
            },
        );
        assert!(result.is_err());
    }

    #[test]
    fn worker_requests_gui_admission_and_cancels_while_waiting() {
        let settings = ContactSheetSettings {
            grid: grid(),
            ppi: 72.0,
            rotate: false,
            caption: None,
            mode: ColorMode::Rgb,
            flatten: false,
            working_cmyk: Vec::new(),
            working_gray: Vec::new(),
            conversion: Default::default(),
        };
        let mut job = ContactSheetWorker::start(
            vec![String::from("unused")],
            settings,
            pictura_codec::Policy::Preserve,
            None,
        );
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(2);
        while job.admission_request().is_none() {
            assert!(std::time::Instant::now() < deadline);
            std::thread::yield_now();
        }
        job.cancel();
        while job.running() {
            assert!(std::time::Instant::now() < deadline);
            std::thread::yield_now();
        }
        assert!(job.finish().is_err());
    }

    #[test]
    fn reservation_survives_cancel_until_worker_exits() {
        let held = std::sync::Arc::new(
            pictura_core::memory::governor()
                .reserve(1, "contact-sheet test")
                .unwrap(),
        );
        let weak = std::sync::Arc::downgrade(&held);
        let settings = ContactSheetSettings {
            grid: grid(),
            ppi: 72.0,
            rotate: false,
            caption: None,
            mode: ColorMode::Rgb,
            flatten: false,
            working_cmyk: Vec::new(),
            working_gray: Vec::new(),
            conversion: Default::default(),
        };
        let job = ContactSheetWorker::start(
            vec![String::from("unused")],
            settings,
            pictura_codec::Policy::Preserve,
            Some(held.clone()),
        );
        drop(held);
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(2);
        while job.admission_request().is_none() {
            assert!(std::time::Instant::now() < deadline);
            std::thread::yield_now();
        }
        assert!(weak.upgrade().is_some());
        drop(job);
        while weak.upgrade().is_some() {
            assert!(std::time::Instant::now() < deadline);
            std::thread::yield_now();
        }
    }

    #[test]
    fn cmyk_page_uses_working_profile() {
        let mut page = ContactSheetPage::new(grid(), 72.0, false, None).unwrap();
        page.add("red", 1, 1, &[255, 0, 0, 255]).unwrap();
        let profile = pictura_codec::Profile::coated_cmyk();
        let page = page
            .finish(
                ColorMode::Cmyk,
                false,
                Some(&profile),
                None,
                Default::default(),
            )
            .unwrap();
        assert_eq!(page.document_color_mode(), ColorMode::Cmyk);
        assert!(pictura_codec::decode_image_resources(&page)
            .iter()
            .any(|resource| resource.id == 1039));
    }

    #[test]
    fn caption_uses_registered_face_and_contains_visible_glyphs() {
        let font = include_bytes!(concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/../../assets/fonts/NotoSans-Regular.ttf"
        ));
        assert!(pictura_render::register_font(
            "Contact Sheet Caption Fixture",
            "",
            font.to_vec()
        ));
        let mut geometry = grid();
        geometry.width = 120.0;
        geometry.height = 48.0;
        geometry.columns = 1;
        geometry.caption_height = 24.0;
        let mut page = ContactSheetPage::new(
            geometry,
            72.0,
            false,
            Some((String::from("Contact Sheet Caption Fixture"), 16.0)),
        )
        .unwrap();
        page.add("Tall glyphs.png", 1, 1, &[200, 30, 40, 255])
            .unwrap();
        let page = page
            .finish(ColorMode::Rgb, false, None, None, Default::default())
            .unwrap();
        let caption = page
            .layers
            .iter()
            .find(|layer| layer.type_tool().is_some())
            .unwrap();
        let tool = caption.type_tool().unwrap();
        let selected_font = tool.style.as_ref().and_then(|style| style.font.as_deref());
        let selected_family = selected_font.and_then(pictura_render::font_family);
        assert_eq!(
            selected_family.as_deref(),
            Some("Contact Sheet Caption Fixture")
        );
        assert!(caption
            .channels()
            .iter()
            .any(|channel| channel.id == -1 && channel.data.iter().any(|alpha| *alpha > 0)));
    }

    #[test]
    fn rejects_bad_geometry_and_pixels() {
        let mut invalid = grid();
        invalid.horizontal_gap = 8.0;
        assert!(ContactSheetPage::new(invalid, 72.0, false, None).is_err());
        let mut page = ContactSheetPage::new(grid(), 72.0, false, None).unwrap();
        assert!(page.add("bad", 2, 1, &[0; 4]).is_err());
        assert!(page
            .finish(ColorMode::Rgb, false, None, None, Default::default())
            .is_err());
    }
}

/// The GUI answers page-admission requests; the worker never accesses the
/// thread-local memory gate or publishes documents itself.
pub(super) struct ContactSheetWorker {
    cancel: std::sync::Arc<std::sync::atomic::AtomicBool>,
    progress: std::sync::Arc<std::sync::atomic::AtomicU32>,
    requests: std::sync::mpsc::Receiver<usize>,
    answers: std::sync::mpsc::Sender<bool>,
    worker: Option<std::thread::JoinHandle<Result<Vec<Document>, String>>>,
}

impl ContactSheetWorker {
    pub(super) fn start(
        paths: Vec<String>,
        settings: ContactSheetSettings,
        policy: pictura_codec::Policy,
        reservation: Option<std::sync::Arc<pictura_core::memory::Reservation<'static>>>,
    ) -> Self {
        use std::sync::atomic::Ordering;
        let cancel = std::sync::Arc::new(std::sync::atomic::AtomicBool::new(false));
        let progress = std::sync::Arc::new(std::sync::atomic::AtomicU32::new(0));
        let (request_tx, requests) = std::sync::mpsc::channel();
        let (answers, answer_rx) = std::sync::mpsc::channel();
        let worker_cancel = cancel.clone();
        let worker_progress = progress.clone();
        let worker = std::thread::spawn(move || {
            let _reservation = reservation;
            let count = paths.len();
            build_pages(
                count,
                &settings,
                &worker_cancel,
                |page| {
                    if request_tx.send(page).is_err() {
                        return false;
                    }
                    loop {
                        if worker_cancel.load(Ordering::Acquire) {
                            return false;
                        }
                        match answer_rx.recv_timeout(std::time::Duration::from_millis(50)) {
                            Ok(answer) => return answer,
                            Err(std::sync::mpsc::RecvTimeoutError::Disconnected) => return false,
                            Err(std::sync::mpsc::RecvTimeoutError::Timeout) => {}
                        }
                    }
                },
                |index| {
                    let source = decode_source(&paths[index], policy)?;
                    worker_progress.store(
                        ((index + 1) as u64 * 1000 / count as u64) as u32,
                        Ordering::Release,
                    );
                    Ok(source)
                },
            )
        });
        Self {
            cancel,
            progress,
            requests,
            answers,
            worker: Some(worker),
        }
    }

    pub(super) fn admission_request(&self) -> Option<usize> {
        self.requests.try_recv().ok()
    }
    pub(super) fn answer_admission(&self, admitted: bool) -> bool {
        self.answers.send(admitted).is_ok()
    }
    pub(super) fn progress(&self) -> u32 {
        self.progress.load(std::sync::atomic::Ordering::Acquire)
    }
    pub(super) fn running(&self) -> bool {
        self.worker.as_ref().is_some_and(|job| !job.is_finished())
    }
    pub(super) fn cancel(&self) {
        self.cancel
            .store(true, std::sync::atomic::Ordering::Release);
    }
    pub(super) fn finish(&mut self) -> Result<Vec<Document>, String> {
        if self.running() {
            return Err("contact-sheet job is still running".into());
        }
        let result = self
            .worker
            .take()
            .ok_or("contact-sheet job already finished")?
            .join()
            .map_err(|_| "contact-sheet worker failed")?;
        if self.cancel.load(std::sync::atomic::Ordering::Acquire) {
            Err("contact sheet cancelled".into())
        } else {
            result
        }
    }
}

impl Drop for ContactSheetWorker {
    fn drop(&mut self) {
        self.cancel();
    }
}
