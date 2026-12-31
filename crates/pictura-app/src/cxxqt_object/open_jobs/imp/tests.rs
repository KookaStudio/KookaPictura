//! Unit coverage for the open worker's decode/apply split (#729).

use super::*;
use pictura_core::{BitDepth, ColorMode, Document, PixelBuffer};
use std::sync::atomic::{AtomicU32, Ordering};

static COUNTER: AtomicU32 = AtomicU32::new(0);

fn temp_path(extension: &str) -> std::path::PathBuf {
    let n = COUNTER.fetch_add(1, Ordering::Relaxed);
    std::env::temp_dir().join(format!(
        "pictura-open-jobs-{}-{n}.{extension}",
        std::process::id()
    ))
}

fn white_psd() -> (std::path::PathBuf, Vec<u8>) {
    let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
    doc.composite
        .edit_data(|data| {
            data.fill(255);
        })
        .expect("pixel edit preserves geometry");
    let bytes = pictura_codec::write_psd(&doc).expect("write PSD");
    let path = temp_path("psd");
    std::fs::write(&path, &bytes).expect("write fixture");
    (path, bytes)
}

fn rgba_document() -> Vec<u8> {
    let mut rgba = vec![0u8; 2 * 4];
    rgba[..4].copy_from_slice(&[255, 0, 0, 255]);
    rgba[4..].copy_from_slice(&[0, 255, 0, 255]);
    rgba
}

/// A 1x1 32-bit PSD whose half-opaque layer holds 2.0 and whose merged
/// composite holds the 1.0 result; opening it must keep the merged store (the
/// display recomposite clamps the layer to 1.0 and halves it).
fn hdr_layer_psd() -> (std::path::PathBuf, Vec<u8>) {
    use pictura_core::{
        BlendMode, Channel, LayerStack, PsdRect, Samples, SourceChannels, SourcePlanes,
    };
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 1,
        right: 1,
    };
    let channel = |id: i16, value: u8| Channel {
        id,
        data: vec![value].into(),
    };
    let f32_plane = |value: f32| Samples::F32(vec![value].into());
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "HDR".to_string(),
        rect,
        opacity: 128,
        blend: BlendMode::Normal,
        channels: vec![
            channel(0, 255),
            channel(1, 255),
            channel(2, 255),
            channel(-1, 255),
        ],
        source_channels: Some(SourceChannels::new(
            BitDepth::ThirtyTwo,
            rect,
            vec![
                (0, f32_plane(2.0)),
                (1, f32_plane(2.0)),
                (2, f32_plane(2.0)),
                (-1, f32_plane(1.0)),
            ],
        )),
        ..Default::default()
    });
    let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
    doc.source
        .set_native(
            Some(BitDepth::ThirtyTwo),
            Some(SourcePlanes {
                depth: BitDepth::ThirtyTwo,
                width: 1,
                height: 1,
                samples: Samples::F32(vec![1.0, 1.0, 1.0].into()),
            }),
        )
        .expect("valid native source");
    doc.composite
        .replace(pictura_core::PixelBuffer {
            width: 1,
            height: 1,
            channels: 3,
            data: vec![255, 255, 255].into(),
        })
        .expect("valid composite");
    doc.layers = LayerStack::from_layers(vec![layer]);
    let bytes = pictura_codec::write_psd(&doc).expect("write 32-bit fixture");
    let path = temp_path("psd");
    std::fs::write(&path, &bytes).expect("write fixture");
    (path, bytes)
}

#[test]
fn open_psd_matches_sync() {
    let (path, _) = white_psd();
    let opened =
        decode_psd(path.to_str().unwrap(), Policy::Preserve, false, &|_, _| {}).expect("decode");
    assert_eq!(opened.doc.width, 4);
    assert_eq!(opened.doc.height, 4);
    assert!(matches!(&opened.path, OpenedPath::Set(Some(p)) if p == path.to_str().unwrap()));
    assert_eq!(opened.source_format, "psd");

    let mut rust = PictureViewRust::default();
    apply_opened(&mut rust, opened);
    assert!(rust.session.doc.is_some());
    assert_eq!(rust.path.as_deref(), Some(path.to_str().unwrap()));
    assert!(!rust.session.dirty);
    assert_eq!(rust.source_format, "psd");
    std::fs::remove_file(path).ok();
}

#[test]
fn opened_hdr_conversion_uses_the_retained_merged_store() {
    let (path, _) = hdr_layer_psd();
    let mut opened =
        decode_psd(path.to_str().unwrap(), Policy::Preserve, false, &|_, _| {}).expect("decode");
    assert_eq!(
        opened.doc.composite.data,
        vec![255, 255, 255],
        "the merged composite stays the store's narrowing"
    );

    pictura_render::convert_depth_exposure_gamma(
        &mut opened.doc,
        BitDepth::Eight,
        pictura_render::ExposureGamma {
            exposure_ev: -1.0,
            gamma: 1.0,
        },
    )
    .expect("HDR conversion");

    // 1.0 with -1 EV is 0.5. The clamped layer recomposite would give 0.25.
    assert_eq!(opened.doc.composite.data, vec![128, 128, 128]);
    assert_eq!(opened.doc.layers.len(), 1, "the merged tone map flattens");
    assert_eq!(opened.doc.layers[0].name, "Background");
    std::fs::remove_file(path).ok();
}

#[test]
fn open_psd_reports_phases() {
    let (path, _) = white_psd();
    let phases = std::cell::RefCell::new(Vec::new());
    let _ = decode_psd(
        path.to_str().unwrap(),
        Policy::Preserve,
        false,
        &|percent, phase| phases.borrow_mut().push((percent, phase.to_string())),
    )
    .expect("decode");
    let phases = phases.into_inner();
    assert_eq!(phases.first().map(|(percent, _)| *percent), Some(5));
    assert!(phases
        .iter()
        .any(|(percent, phase)| *percent == 25 && phase == "Decoding"));
    assert!(phases
        .iter()
        .any(|(percent, phase)| *percent == 65 && phase == "Compositing"));
    assert!(phases
        .iter()
        .any(|(percent, phase)| *percent == 90 && phase == "Preparing layers"));
    assert!(phases.windows(2).all(|pair| pair[0].0 <= pair[1].0));
    std::fs::remove_file(path).ok();
}

#[test]
fn open_image_matches_sync() {
    let rgba = rgba_document();
    let webp = pictura_codec::encode_webp(&rgba, 2, 1).expect("encode WebP");
    let path = temp_path("webp");
    std::fs::write(&path, &webp).expect("write fixture");

    let expected = path.to_str().unwrap().to_string();
    let opened = decode_image(path.to_str().unwrap(), false, &|_, _| {}).expect("decode");
    assert_eq!(opened.doc.width, 2);
    assert_eq!(opened.doc.height, 1);
    assert!(
        matches!(&opened.path, OpenedPath::Set(Some(p)) if p == &expected),
        "a raster open records its path"
    );
    assert_eq!(opened.source_format, "webp");
    assert_eq!(opened.target.single(), Some("0"));

    let mut rust = PictureViewRust::default();
    apply_opened(&mut rust, opened);
    assert!(rust.session.doc.is_some());
    assert_eq!(rust.path.as_deref(), Some(expected.as_str()));
    assert!(!rust.session.dirty);
    assert_eq!(rust.source_format, "webp");
    std::fs::remove_file(path).ok();
}

#[test]
fn open_smart_object_matches_sync() {
    let (path, _) = white_psd();
    let opened =
        decode_smart_object(path.to_str().unwrap(), false, &|_, _| {}).expect("smart object");
    assert_eq!(opened.doc.layers.len(), 1);
    assert!(opened.doc.layers[0].smart_object().is_some());
    assert!(matches!(opened.path, OpenedPath::Set(None)));
    assert_eq!(opened.source_format, "psd");
    std::fs::remove_file(path).ok();
}

#[test]
fn import_render_matches_sync() {
    let raster = Raster {
        width: 2,
        height: 1,
        rgba: rgba_document(),
    };
    let spec = ImportSpec {
        width: 2,
        height: 1,
        anti_alias: true,
        mode: "rgb".to_string(),
        depth: 8,
        ppi: 300.0,
        per_cm: false,
        name: "page.png".to_string(),
    };
    let opened = imported_document(&raster, &spec, false, &|_, _| {}).expect("import");
    assert_eq!(opened.doc.width, 2);
    assert_eq!(opened.doc.height, 1);
    assert_eq!(opened.doc.layers[0].name, "Layer 1");
    assert!(matches!(opened.path, OpenedPath::Set(None)));
    assert_eq!(opened.target.single(), Some("0"));
    assert_eq!(opened.source_format, "psd");
}

#[test]
fn cancelled_open_result_is_dropped() {
    let (path, _) = white_psd();
    let opened =
        decode_psd(path.to_str().unwrap(), Policy::Preserve, false, &|_, _| {}).expect("decode");
    let mut rust = PictureViewRust::default();
    let request = rust.begin_open_request();
    rust.opening.set_cancelled(true);
    assert!(!apply_if_current(&mut rust, request, Some(opened)));
    assert!(rust.session.doc.is_none());

    let opened =
        decode_psd(path.to_str().unwrap(), Policy::Preserve, false, &|_, _| {}).expect("decode");
    rust.opening.set_cancelled(false);
    assert!(apply_if_current(&mut rust, request, Some(opened)));
    assert!(rust.session.doc.is_some());
    std::fs::remove_file(path).ok();
}

#[test]
fn a_stale_async_install_is_discarded() {
    let (path, _) = white_psd();
    let opened =
        decode_psd(path.to_str().unwrap(), Policy::Preserve, false, &|_, _| {}).expect("decode");
    let mut rust = PictureViewRust::default();
    let stale = rust.begin_open_request();
    // A newer request supersedes the first one.
    let current = rust.begin_open_request();
    assert_ne!(stale, current);

    assert!(
        !apply_if_current(&mut rust, stale, Some(opened)),
        "the late install is dropped"
    );
    assert!(rust.session.doc.is_none(), "the document is unchanged");
    assert_eq!(rust.session.history.count(), 0);

    let opened =
        decode_psd(path.to_str().unwrap(), Policy::Preserve, false, &|_, _| {}).expect("decode");
    assert!(
        apply_if_current(&mut rust, current, Some(opened)),
        "the current install lands"
    );
    assert!(rust.session.doc.is_some());
    std::fs::remove_file(path).ok();
}

#[test]
fn pdf_open_status_classifies() {
    let path = temp_path("pdf");
    std::fs::write(&path, b"%PDF-1.4\n%%EOF\n").expect("write fixture");
    assert!(matches!(
        decode_pdf(path.to_str().unwrap(), "", Policy::Preserve, false),
        PdfOpen::None
    ));
    std::fs::remove_file(&path).ok();
    assert!(matches!(
        decode_pdf(path.to_str().unwrap(), "", Policy::Preserve, false),
        PdfOpen::None
    ));
}

fn profile_jpeg(icc: &[u8]) -> Vec<u8> {
    let jpeg = [0xFF, 0xD8, 0xFF, 0xD9];
    pictura_codec::embed_raster_metadata(
        &jpeg,
        "jpg",
        &pictura_codec::RasterMetadata {
            icc: Some(icc.to_vec()),
            ..pictura_codec::RasterMetadata::default()
        },
    )
    .expect("embed ICC")
}

fn profile_rgba_document() -> Document {
    Document::from_rgba("profile", 1, 1, &[200, 50, 100, 255])
}

#[test]
fn raster_import_policy_preserve() {
    let icc = pictura_codec::Profile::adobe_rgb().to_icc();
    let bytes = profile_jpeg(&icc);
    let mut doc = profile_rgba_document();
    let before = doc.composite.data.to_vec();
    super::apply_raster_profile(
        &mut doc,
        &bytes,
        Policy::Preserve,
        pictura_codec::ConversionOptions::default(),
    );
    assert_eq!(
        doc.source.working_profile().as_deref(),
        Some(icc.as_slice())
    );
    assert!(doc.source.original_profile().is_none());
    assert_eq!(doc.composite.data.to_vec(), before);
}

#[test]
fn raster_import_policy_convert() {
    let icc = pictura_codec::Profile::adobe_rgb().to_icc();
    let bytes = profile_jpeg(&icc);
    let mut doc = profile_rgba_document();
    let before = doc.composite.data.to_vec();
    super::apply_raster_profile(
        &mut doc,
        &bytes,
        Policy::Convert,
        pictura_codec::ConversionOptions::default(),
    );
    assert_eq!(
        doc.source.original_profile().as_deref(),
        Some(icc.as_slice())
    );
    assert!(doc.source.working_profile().is_none());
    assert_ne!(doc.composite.data.to_vec(), before);
}

#[test]
fn raster_import_policy_off() {
    let icc = pictura_codec::Profile::adobe_rgb().to_icc();
    let bytes = profile_jpeg(&icc);
    let mut doc = profile_rgba_document();
    let before = doc.composite.data.to_vec();
    super::apply_raster_profile(
        &mut doc,
        &bytes,
        Policy::Off,
        pictura_codec::ConversionOptions::default(),
    );
    assert!(doc.source.working_profile().is_none());
    assert!(doc.source.original_profile().is_none());
    assert_eq!(doc.composite.data.to_vec(), before);
}

#[test]
fn raster_import_policy_malformed_profile() {
    let mut jpeg = vec![0xFF, 0xD8];
    jpeg.extend_from_slice(&[0xFF, 0xE2, 0x00, 0x18]);
    jpeg.extend_from_slice(b"ICC_PROFILE\0");
    jpeg.extend_from_slice(&[1, 1]);
    jpeg.extend_from_slice(b"not an ICC profile");
    jpeg.extend_from_slice(&[0xFF, 0xD9]);
    let mut doc = profile_rgba_document();
    super::apply_raster_profile(
        &mut doc,
        &jpeg,
        Policy::Convert,
        pictura_codec::ConversionOptions::default(),
    );
    assert!(doc.source.working_profile().is_none());
    assert!(doc.source.original_profile().is_none());
}

const MIB: u64 = 1024 * 1024;
const GIB: u64 = 1024 * MIB;

/// Pin this thread's host reading to `available` bytes and the scratch disks
/// to `scratch` bytes, returning the governor's room.
fn pin(available: Option<u64>, scratch: i64) -> Option<u64> {
    pictura_core::memory::set_host_for_test(Some(pictura_core::memory::HostReading {
        available,
        ..Default::default()
    }));
    super::super::super::helpers::memory_gate::set_scratch_available_for_test(scratch);
    pictura_core::memory::governor().room()
}

fn unpin() {
    pictura_core::memory::set_host_for_test(None);
    super::super::super::helpers::memory_gate::set_scratch_available_for_test(-1);
}

// [oo_budget]
#[test]
fn open_budget_adds_scratch_to_the_tile_allowance() {
    let default = pictura_codec::ImageBudget::default();
    for scratch in [10 * GIB, 0] {
        let room = pin(Some(3 * GIB + 256 * MIB), scratch as i64).expect("a room");
        let (budget, bounded) = open_budget();
        assert!(bounded);
        let contiguous = room / 3 * 2;
        assert_eq!(
            budget.max_document_bytes,
            default.max_document_bytes.min(contiguous)
        );
        assert_eq!(
            budget.max_tiled_bytes,
            contiguous + scratch,
            "scratch {scratch}"
        );
    }
    assert_eq!(pin(None, 10 * GIB as i64), None, "no reading, no room");
    let (budget, bounded) = open_budget();
    assert!(!bounded);
    assert_eq!(budget.max_tiled_bytes, budget.max_document_bytes);
    unpin();
}

// [oo_admits]
#[test]
fn an_open_larger_than_the_room_is_admitted_with_scratch() {
    // 1024² of noise in four channels: 4 MiB of tiles, while a channel's
    // strip is about a quarter of a MiB.
    let side = 1024usize;
    let rgba: Vec<u8> = (0..side * side * 4)
        .map(|i| (i as u32).wrapping_mul(2_654_435_761).rotate_right(13) as u8)
        .collect();
    let doc = Document::from_rgba("Noise", side as u32, side as u32, &rgba);
    let path = temp_path("psd");
    std::fs::write(&path, pictura_codec::write_psd(&doc).expect("write")).expect("fixture");
    let path_str = path.to_str().unwrap();

    // Find an available amount whose room is 4.5 MiB: two thirds of it
    // (3 MiB) hold the strips, the merged transparency plane and the RLE row
    // table, but not the 4 MiB of tiles.
    let mut available = 4 * MIB;
    while pin(Some(available), 0).unwrap_or(0) < 9 * MIB / 2 {
        available += MIB / 4;
    }
    let tiles = 4 * side as u64 * side as u64;
    assert!(open_budget().0.max_tiled_bytes < tiles);

    pin(Some(available), (64 * GIB) as i64);
    let opened = decode_psd(path_str, Policy::Preserve, false, &|_, _| {});
    assert!(opened.is_some(), "scratch holds the tiles");
    assert!(!open_refused_for_memory());
    assert_eq!(
        opened.unwrap().doc.layers[0].channels(),
        doc.layers[0].channels()
    );

    pin(Some(available), 0);
    assert!(decode_psd(path_str, Policy::Preserve, false, &|_, _| {}).is_none());
    assert!(open_refused_for_memory(), "the refusal is for memory");
    unpin();
    std::fs::remove_file(path).ok();
}

// ---- Lazy, file-backed open (#1218) ----

const LW: u32 = 600;
const LH: u32 = 520;
const GRAY: u8 = 128;

fn noise(seed: u32, n: usize) -> Vec<u8> {
    (0..n as u32)
        .map(|i| (i.wrapping_add(seed).wrapping_mul(2_654_435_761) >> 13) as u8)
        .collect()
}

/// An opaque noise Background under a partly transparent noise layer, saved
/// with a uniform gray merged image: the file's picture and the layers' tell
/// apart at every pixel.
fn lazy_psd() -> std::path::PathBuf {
    let mut rgba = noise(1, (LW * LH * 4) as usize);
    rgba.as_chunks_mut::<4>()
        .0
        .iter_mut()
        .for_each(|px| px[3] = 255);
    let mut doc = Document::from_rgba("Background", LW, LH, &rgba);
    let bottom = doc.layers.get_mut(0).expect("a layer");
    bottom.channels_mut().retain(|c| c.id != -1);
    bottom.background = true;
    let top = Document::from_rgba("Top", 300, 200, &noise(9, 300 * 200 * 4));
    let mut layer = top.layers.get(0).expect("a layer").clone();
    layer.rect.left += 150;
    layer.rect.right += 150;
    layer.rect.top += 100;
    layer.rect.bottom += 100;
    doc.layers.push(layer).expect("push");
    let plane = (LW * LH) as usize;
    let mut merged = vec![GRAY; plane * 4];
    merged[plane * 3..].fill(255);
    doc.composite
        .replace(PixelBuffer {
            width: LW,
            height: LH,
            channels: 4,
            data: merged.into(),
        })
        .expect("valid composite");
    let path = temp_path("psd");
    std::fs::write(&path, pictura_codec::write_psd(&doc).expect("write")).expect("fixture");
    path
}

fn lazy_view(path: &std::path::Path) -> PictureViewRust {
    let opened =
        decode_psd(path.to_str().unwrap(), Policy::Preserve, false, &|_, _| {}).expect("open");
    assert!(
        opened.preview.is_some(),
        "the fixture offers its merged image"
    );
    let mut view = PictureViewRust {
        gpu_compute: false,
        ..Default::default()
    };
    apply_opened(&mut view, opened);
    view
}

fn whole_rect(w: u32, h: u32) -> pictura_core::PsdRect {
    pictura_core::PsdRect {
        top: 0,
        left: 0,
        bottom: h as i32,
        right: w as i32,
    }
}

/// Whether every layer channel tile is still away in the file.
fn layers_untouched(view: &PictureViewRust) -> bool {
    let doc = view.session.doc.as_ref().expect("document");
    doc.layers
        .iter()
        .flat_map(|l| l.channels().iter())
        .all(|c| {
            (0..c.data.tile_count())
                .all(|i| c.data.tile_residency(i) == Some(pictura_core::Residency::Backed))
        })
}

/// The tiles of `level` against a whole rebuild from the layers.
fn assert_tiles_are_the_layers(view: &PictureViewRust, level: i32) {
    let doc = view.session.doc.as_ref().expect("document");
    let source = super::super::super::tiles::display_region(doc, whole_rect(LW, LH), false);
    let planes = super::super::super::image_view::planes_of(&source).expect("RGBA");
    let pyramid = pictura_render::ViewPyramid::rebuild(planes);
    let (w, h) = view.frame.cache.borrow().level_size(level as usize);
    let (crop, missing) = view.tile_crop(
        pictura_render::TileSource::Composite,
        level,
        whole_rect(w, h),
    );
    assert!(missing.is_empty());
    assert_eq!(
        crop.data(),
        pyramid
            .crop(planes, level as usize, whole_rect(w, h))
            .data()
    );
}

// [sb_first_paint]
#[test]
fn first_paint_shows_the_files_merged_image() {
    let path = lazy_psd();
    let view = lazy_view(&path);
    let level = view.display_level_count() - 1;
    let (w, h) = view.frame.cache.borrow().level_size(level as usize);
    let (crop, missing) = view.tile_crop(
        pictura_render::TileSource::Composite,
        level,
        whole_rect(w, h),
    );
    assert!(missing.is_empty(), "a small document builds at once");
    assert!(crop
        .data()
        .as_chunks::<4>()
        .0
        .iter()
        .all(|px| *px == [GRAY, GRAY, GRAY, 255]));
    assert!(layers_untouched(&view), "no layer tile was decoded");
    std::fs::remove_file(path).ok();
}

// [sb_first_edit]
#[test]
fn an_edit_replaces_the_merged_preview() {
    let path = lazy_psd();
    let mut view = lazy_view(&path);
    let level = view.display_level_count() - 1;
    let (w, h) = view.frame.cache.borrow().level_size(level as usize);
    drop(view.tile_crop(
        pictura_render::TileSource::Composite,
        level,
        whole_rect(w, h),
    ));
    {
        let doc = view.session.doc.as_mut().expect("document");
        let top = doc.layers.get_mut(1).expect("the top layer");
        top.channels_mut()[0]
            .data
            .write_rect_from(0..50, 0..40, 300, &[250u8; 50 * 40]);
    }
    view.refresh_display_rect(pictura_core::PsdRect {
        top: 100,
        left: 150,
        bottom: 140,
        right: 200,
    });
    assert!(
        view.tiles.preview.borrow().is_none(),
        "the preview is dropped"
    );
    for level in 0..view.display_level_count() {
        assert_tiles_are_the_layers(&view, level);
    }
    std::fs::remove_file(path).ok();
}

// [sb_picture]
#[test]
fn picture_reads_layers_while_the_preview_shows() {
    let path = lazy_psd();
    let view = lazy_view(&path);
    // Level-0 tiles from the preview, which the picture must not reuse.
    drop(view.tile_crop(pictura_render::TileSource::Composite, 0, whole_rect(LW, LH)));
    let doc = view.session.doc.as_ref().expect("document");
    let picture = super::super::super::picture::picture(doc, &view);
    let layers = pictura_render::composite_region(doc, whole_rect(LW, LH));
    assert!(view.tiles.preview.borrow().is_some());
    assert!(*picture == layers, "the picture is the layers'");
    assert!(layers.data.as_slice()[..LW as usize]
        .iter()
        .any(|&v| v != GRAY));
    std::fs::remove_file(path).ok();
}

/// Save as the save job does: the save view, encoded, landed atomically.
fn save_to(doc: &Document, path: &std::path::Path) -> Vec<u8> {
    let view = pictura_render::save_view(doc);
    let bytes = pictura_codec::write_psd(&view).expect("encode");
    super::super::super::helpers::safe_io::write_atomically(path.to_str().unwrap(), &bytes, false)
        .expect("save");
    bytes
}

// [sb_save_over]
#[test]
fn save_over_source_with_backed_tiles() {
    let path = lazy_psd();
    let bytes = std::fs::read(&path).unwrap();
    let mut lazy = decode_psd(path.to_str().unwrap(), Policy::Preserve, false, &|_, _| {})
        .expect("lazy open")
        .doc;
    let mut eager = pictura_codec::read_psd_within_options(
        &bytes,
        &open_options(Policy::Preserve),
        pictura_codec::ImageBudget::default(),
    )
    .expect("eager open");
    save_to(&lazy, &path);
    for doc in [&mut lazy, &mut eager] {
        let top = doc.layers.get_mut(1).expect("the top layer");
        top.channels_mut()[1]
            .data
            .write_rect_from(10..60, 5..45, 300, &[7u8; 50 * 40]);
    }
    let lazy_bytes = save_to(&lazy, &path);
    let eager_path = temp_path("psd");
    let eager_bytes = save_to(&eager, &eager_path);
    assert!(
        lazy_bytes == eager_bytes,
        "the edit saves as on an eager open"
    );
    std::fs::remove_file(path).ok();
    std::fs::remove_file(eager_path).ok();
}

#[test]
fn pcx_open_save_preserves_duplicate_palette_indices() {
    let mut bytes = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/pcx_indexed.pcx"
    ))
    .to_vec();
    let palette = bytes.len() - 768;
    bytes.copy_within(palette..palette + 3, palette + 3);
    let input = temp_path("pcx");
    let output = temp_path("pcx");
    std::fs::write(&input, bytes).unwrap();
    let opened =
        decode_image(input.to_str().unwrap(), false, &|_, _| {}).expect("open indexed PCX");
    assert_eq!(opened.doc.source.mode(), Some(ColorMode::Indexed));
    let source = opened.doc.source.planes().as_ref().unwrap();
    assert_eq!(source.samples.narrow_to_u8(), [0, 1, 2, 3]);
    pictura_codec::save_document(
        pictura_codec::SaveKind::Pcx,
        &opened.doc,
        &pictura_codec::SaveOptions::default(),
        &output,
    )
    .unwrap();
    let saved = std::fs::read(&output).unwrap();
    let decoded = pictura_codec::decode_pcx(&saved, pictura_codec::ImageBudget::default()).unwrap();
    match decoded.native.unwrap() {
        pictura_codec::PcxNative::Indexed { indices, .. } => assert_eq!(indices, [0, 1, 2, 3]),
        _ => panic!("expected indexed output"),
    }
    std::fs::remove_file(input).ok();
    std::fs::remove_file(output).ok();
}

#[test]
fn pcx_open_save_preserves_grayscale() {
    let mut bytes = vec![0u8; 128];
    bytes[0] = 10;
    bytes[1] = 5;
    bytes[2] = 1;
    bytes[3] = 8;
    bytes[8] = 1;
    bytes[65] = 1;
    bytes[66] = 2;
    bytes[68] = 2;
    bytes.extend_from_slice(&[10, 20]);
    let input = temp_path("pcx");
    let output = temp_path("pcx");
    std::fs::write(&input, bytes).unwrap();
    let opened =
        decode_image(input.to_str().unwrap(), false, &|_, _| {}).expect("open grayscale PCX");
    assert_eq!(opened.doc.source.mode(), Some(ColorMode::Grayscale));
    pictura_codec::save_document(
        pictura_codec::SaveKind::Pcx,
        &opened.doc,
        &pictura_codec::SaveOptions::default(),
        &output,
    )
    .unwrap();
    let saved = std::fs::read(&output).unwrap();
    assert_eq!((saved[3], saved[65], saved[68]), (8, 1, 2));
    std::fs::remove_file(input).ok();
    std::fs::remove_file(output).ok();
}

#[test]
fn iff_open_save_preserves_indexed() {
    let bytes = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/iff_indexed.iff"
    ));
    let input = temp_path("iff");
    let output = temp_path("iff");
    std::fs::write(&input, bytes).unwrap();
    let opened =
        decode_image(input.to_str().unwrap(), false, &|_, _| {}).expect("open indexed IFF");
    assert_eq!(opened.doc.source.mode(), Some(ColorMode::Indexed));
    let source = opened.doc.source.planes().as_ref().unwrap();
    assert_eq!(source.samples.narrow_to_u8(), [0, 1, 2, 3, 4, 5, 6, 7]);
    pictura_codec::save_document(
        pictura_codec::SaveKind::Iff,
        &opened.doc,
        &pictura_codec::SaveOptions::default(),
        &output,
    )
    .unwrap();
    let saved = std::fs::read(&output).unwrap();
    let decoded = pictura_codec::decode_iff(&saved, pictura_codec::ImageBudget::default()).unwrap();
    match decoded.native.unwrap() {
        pictura_codec::IffNative::Indexed { indices, .. } => {
            assert_eq!(indices, [0, 1, 2, 3, 4, 5, 6, 7])
        }
    }
    std::fs::remove_file(input).ok();
    std::fs::remove_file(output).ok();
}

fn open_jpeg2000_fixture(bytes: &[u8], policy: Policy) -> Document {
    let path = temp_path("jp2");
    std::fs::write(&path, bytes).expect("write fixture");
    let opened = decode_image_with_policy(path.to_str().unwrap(), policy, false, &|_, _| {})
        .expect("open JPEG 2000");
    std::fs::remove_file(path).expect("remove fixture");
    opened.doc
}

fn native_values(doc: &Document, id: i16) -> Vec<u16> {
    let store = doc.layers.last().unwrap().source_channels.as_ref().unwrap();
    let (_, Samples::U16(values)) = store.planes.iter().find(|(cid, _)| *cid == id).unwrap() else {
        panic!("expected a native 16-bit channel");
    };
    values.to_vec()
}

#[test]
fn jpeg2000_gray16_alpha_import() {
    let bytes = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/gray-alpha16.jp2"
    ));
    let doc = open_jpeg2000_fixture(bytes, Policy::Preserve);
    assert_eq!(doc.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
    assert_eq!(&native_values(&doc, 0)[..2], &[123, 1100]);
    assert_eq!(&native_values(&doc, -1)[..2], &[124, 1101]);
}

#[test]
fn jpeg2000_rgba16_import() {
    let bytes = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/rgba16.jp2"
    ));
    let doc = open_jpeg2000_fixture(bytes, Policy::Preserve);
    assert_eq!(doc.document_color_mode(), ColorMode::Rgb);
    assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
    assert_eq!(&native_values(&doc, 0)[..2], &[123, 1100]);
    assert_eq!(&native_values(&doc, -1)[..2], &[124, 1101]);
}

#[test]
fn jpeg2000_raw16_import() {
    let gray = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/gray16.j2k"
    ));
    let rgb = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/rgb16.j2k"
    ));
    for (bytes, mode) in [
        (&gray[..], ColorMode::Grayscale),
        (&rgb[..], ColorMode::Rgb),
    ] {
        let doc = open_jpeg2000_fixture(bytes, Policy::Preserve);
        assert_eq!(doc.document_color_mode(), mode);
        assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
        assert_eq!(&native_values(&doc, 0)[..2], &[123, 1100]);
    }
}

#[test]
fn jpeg2000_profile_policy() {
    let rgb = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/rgba16-icc.jp2"
    ));
    let preserved = open_jpeg2000_fixture(rgb, Policy::Preserve);
    assert!(preserved.source.working_profile().is_some());
    assert_eq!(preserved.document_bit_depth(), BitDepth::Sixteen);
    let ignored = open_jpeg2000_fixture(rgb, Policy::Off);
    assert!(ignored.source.working_profile().is_none());
    assert_eq!(native_values(&ignored, -1), native_values(&preserved, -1));
}

#[test]
fn jpeg2000_gray16_profile_policies() {
    let gray = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/gray-alpha16-icc.jp2"
    ));
    let preserve = open_jpeg2000_fixture(gray, Policy::Preserve);
    let off = open_jpeg2000_fixture(gray, Policy::Off);
    let convert = open_jpeg2000_fixture(gray, Policy::Convert);
    assert_eq!(preserve.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(off.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(convert.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(convert.document_bit_depth(), BitDepth::Sixteen);
    assert!(preserve.source.working_profile().is_some());
    assert!(convert.source.original_profile().is_some());
    assert_eq!(native_values(&preserve, -1), native_values(&convert, -1));
    assert_eq!(native_values(&preserve, 0), native_values(&off, 0));

    let marker = b"<x:xmpmeta>gray-profile-conversion</x:xmpmeta>";
    let mut tagged = gray.to_vec();
    let at = tagged.windows(4).position(|v| v == b"jp2c").unwrap() - 4;
    let mut uuid = Vec::new();
    uuid.extend_from_slice(&((24 + marker.len()) as u32).to_be_bytes());
    uuid.extend_from_slice(b"uuid");
    uuid.extend_from_slice(&[
        0xbe, 0x7a, 0xcf, 0xcb, 0x97, 0xa9, 0x42, 0xe8, 0x9c, 0x71, 0x99, 0x94, 0x91, 0xe3, 0xaf,
        0xac,
    ]);
    uuid.extend_from_slice(marker);
    tagged.splice(at..at, uuid);
    let converted = open_jpeg2000_fixture(&tagged, Policy::Convert);
    assert!(pictura_codec::decode_image_resources(&converted)
        .iter()
        .any(|r| r.id == pictura_codec::XMP_METADATA && r.data == marker));
    let path = temp_path("jp2");
    let settings = pictura_codec::SaveOptions {
        jpeg2000_explicit: true,
        jpeg2000_xmp: true,
        ..Default::default()
    };
    pictura_codec::save_document(pictura_codec::SaveKind::Jp2, &converted, &settings, &path)
        .unwrap();
    let saved = std::fs::read(&path).unwrap();
    std::fs::remove_file(path).ok();
    assert!(saved.windows(marker.len()).any(|v| v == marker));
}

#[test]
fn jpeg2000_gray_convert_stays_grayscale() {
    let gray = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/gray-alpha16-icc.jp2"
    ));
    let preserve = open_jpeg2000_fixture(gray, Policy::Preserve);
    let embedded = preserve.source.working_profile().clone().expect("embedded");
    let src = pictura_codec::Profile::from_icc(&embedded).expect("gray profile");
    let convert = open_jpeg2000_fixture(gray, Policy::Convert);
    assert_eq!(convert.document_color_mode(), ColorMode::Grayscale);
    let working = pictura_codec::Profile::gray_gamma22().to_icc();
    assert_eq!(
        convert.source.working_profile().as_deref(),
        Some(working.as_slice())
    );
    assert_eq!(
        convert.source.original_profile().as_deref(),
        Some(&embedded[..])
    );
    let options = pictura_codec::ConversionOptions::default();
    let expected = pictura_codec::convert_space_16(
        &src,
        &pictura_codec::Profile::gray_gamma22(),
        &native_values(&preserve, 0),
        options.intent,
        options.black_point_compensation,
    )
    .expect("lcms2 16-bit");
    for (actual, expected) in native_values(&convert, 0).iter().zip(&expected) {
        assert!((i32::from(*actual) - i32::from(*expected)).abs() <= 257);
    }
}

#[test]
fn gray_tagged_raster_converts_to_srgb() {
    let icc = pictura_codec::Profile::gray_gamma18().to_icc();
    let bytes = profile_jpeg(&icc);
    let mut doc = Document::from_rgba("gray", 1, 1, &[128, 128, 128, 255]);
    super::convert_gray_tagged_raster(
        &mut doc,
        &bytes,
        Policy::Preserve,
        pictura_codec::ConversionOptions::default(),
    );
    let options = pictura_codec::ConversionOptions::default();
    let expected = pictura_codec::convert_space(
        &pictura_codec::Profile::gray_gamma18(),
        &pictura_codec::Profile::srgb(),
        &[128],
        options.intent,
        options.black_point_compensation,
    )
    .expect("lcms2");
    let channels: Vec<u8> = (0..3).map(|c| doc.composite.data[c]).collect();
    for (actual, expected) in channels.iter().zip(&expected) {
        assert!(
            actual.abs_diff(*expected) <= 1,
            "{channels:?} vs {expected:?}"
        );
    }
    assert_ne!(channels[0], 128);
    assert_eq!(
        doc.source.original_profile().as_deref(),
        Some(icc.as_slice())
    );
    let mut off = Document::from_rgba("gray", 1, 1, &[128, 128, 128, 255]);
    super::convert_gray_tagged_raster(
        &mut off,
        &bytes,
        Policy::Off,
        pictura_codec::ConversionOptions::default(),
    );
    assert_eq!(off.composite.data[0], 128);
}

#[test]
fn jpeg2000_headless_import() {
    let bytes = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/rgba16.jp2"
    ));
    let doc = open_jpeg2000_fixture(bytes, Policy::Preserve);
    assert_eq!(
        (doc.width, doc.height, doc.document_bit_depth()),
        (8, 8, BitDepth::Sixteen)
    );
    assert_eq!(&native_values(&doc, -1)[..2], &[124, 1101]);
}

#[test]
fn jpeg2000_indexed_profile_off_keeps_palette() {
    let bytes = include_bytes!(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../pictura-codec/tests/fixtures/jpeg2000/indexed300-icc.jp2"
    ));
    let doc = open_jpeg2000_fixture(bytes, Policy::Off);
    assert!(doc.source.working_profile().is_none());
    let path = temp_path("jp2");
    pictura_codec::save_document(
        pictura_codec::SaveKind::Jp2,
        &doc,
        &pictura_codec::SaveOptions::default(),
        &path,
    )
    .expect("save untagged JP2");
    let saved = std::fs::read(&path).unwrap();
    std::fs::remove_file(path).unwrap();
    assert!(saved.windows(4).any(|window| window == b"pclr"));
}

fn avif_fixture(name: &str) -> Vec<u8> {
    std::fs::read(
        std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../pictura-codec/tests/fixtures/avif")
            .join(name),
    )
    .expect("AVIF fixture")
}

#[test]
fn avif_open_applies_profile_policy() {
    let icc = std::fs::read(
        std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../pictura-codec/tests/fixtures/psd_icc_rgb.icc"),
    )
    .expect("profile fixture");
    // Content decides: the AVIF opens under a PNG name.
    let open = |policy: Policy| {
        let path = temp_path("png");
        std::fs::write(&path, avif_fixture("meta.avif")).expect("write fixture");
        let opened = decode_image_with_policy(path.to_str().unwrap(), policy, false, &|_, _| {})
            .expect("open AVIF");
        std::fs::remove_file(path).expect("remove fixture");
        opened
    };
    let preserved = open(Policy::Preserve);
    assert_eq!(preserved.source_format, "avif");
    assert_eq!(
        preserved.doc.source.working_profile().as_deref(),
        Some(icc.as_slice())
    );
    let converted = open(Policy::Convert);
    assert_eq!(
        converted.doc.source.original_profile().as_deref(),
        Some(icc.as_slice())
    );
    assert_ne!(
        converted.doc.layers[0].channels(),
        preserved.doc.layers[0].channels(),
        "Adobe RGB pixels are converted to the working space"
    );
    let off = open(Policy::Off);
    assert!(off.doc.source.working_profile().is_none());
    assert_eq!(
        off.doc.layers[0].channels(),
        preserved.doc.layers[0].channels()
    );
}

#[test]
fn decode_import_routes_avif_to_engine() {
    let (rgba, width, height) =
        decode_import(&avif_fixture("rgba8.avif")).expect("the engine decodes AVIF");
    assert_eq!((width, height), (16, 12));
    assert!(rgba[3] <= 4, "column 0 is transparent");
    assert!(rgba[15 * 4 + 3] >= 251, "column 15 is opaque");
}

fn exr_fixture(name: &str) -> Vec<u8> {
    std::fs::read(
        std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../pictura-codec/tests/fixtures/exr")
            .join(name),
    )
    .expect("OpenEXR fixture")
}

#[test]
fn exr_open_ignores_the_profile_policy() {
    let floats = |doc: &Document| match &doc.source.planes().as_ref().unwrap().samples {
        Samples::F32(v) => v.to_vec(),
        _ => panic!("expected 32-bit samples"),
    };
    // Content decides: the OpenEXR file opens under a PNG name.
    let opened = [Policy::Preserve, Policy::Convert, Policy::Off].map(|policy| {
        let path = temp_path("png");
        std::fs::write(&path, exr_fixture("rec2020.exr")).expect("write fixture");
        let opened = decode_image_with_policy(path.to_str().unwrap(), policy, false, &|_, _| {})
            .expect("open OpenEXR");
        std::fs::remove_file(path).expect("remove fixture");
        assert_eq!(opened.source_format, "exr");
        assert_eq!(opened.doc.source.depth(), Some(BitDepth::ThirtyTwo));
        assert!(opened.doc.source.working_profile().is_some());
        opened
    });
    for other in &opened[1..] {
        assert_eq!(floats(&other.doc), floats(&opened[0].doc));
        assert_eq!(
            other.doc.source.working_profile(),
            opened[0].doc.source.working_profile()
        );
    }
}

#[test]
fn decode_import_routes_exr_to_engine() {
    let (rgba, width, height) =
        decode_import(&exr_fixture("rgb-half.exr")).expect("the engine decodes OpenEXR");
    assert_eq!((width, height), (16, 12));
    // Row 0 is (x / 4, -0.25, x / 16) in linear light.
    let encode = |v: f64| ((1.055 * v.powf(1.0 / 2.4) - 0.055) * 255.0).round() as i32;
    let pixel = |x: usize| &rgba[x * 4..x * 4 + 4];
    assert!((i32::from(pixel(2)[0]) - encode(0.5)).abs() <= 1);
    assert_eq!(pixel(2)[1], 0);
    assert!((i32::from(pixel(2)[2]) - encode(0.125)).abs() <= 1);
    assert_eq!(pixel(8)[0], 255, "values above 1 clip at white");
    assert_eq!(pixel(8)[3], 255);
}
