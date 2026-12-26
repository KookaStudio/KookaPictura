use std::sync::atomic::AtomicBool;
use std::time::{Duration, Instant};

use pictura_codec::hdr_preview::PreviewOptions;
use pictura_core::{
    rec601_luma, BitDepth, Channel, ColorMode, Document, PixelBuffer, Samples, SourcePlanes,
};

use super::compute::{luma16, Bins, COLOR_PLANES};
use super::imp::{cached_level, compute, HistogramJob, Request};
use super::plates;
use super::source::Source;
use super::stats::{stats, Pointer};
use crate::cxxqt_object::layer_codec::adjustment_layer;
use crate::cxxqt_object::tests::pixel_layer;

const RED: usize = 0;
const LUMA: usize = 3;

fn request(source: Source, path: Option<&str>, uncached: bool, level: usize) -> Request {
    Request {
        source,
        path: path.map(str::to_owned),
        uncached,
        level,
        snapshot: None,
        hdr: PreviewOptions::default(),
        allow_retained: true,
    }
}

fn run(doc: &Document, request: &Request) -> Bins {
    compute(doc, request, &AtomicBool::new(false)).expect("not cancelled")
}

fn filled(w: u32, h: u32, rgb: (u8, u8, u8)) -> Document {
    let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
    doc.layers.push(pixel_layer("fill", w, h, rgb)).unwrap();
    doc
}

fn source_mode_doc(mode: ColorMode, plates: Vec<u8>, rgb: Vec<u8>) -> Document {
    source_mode_doc_sized(2, 2, mode, plates, rgb)
}

fn source_mode_doc_sized(
    width: u32,
    height: u32,
    mode: ColorMode,
    plates: Vec<u8>,
    rgb: Vec<u8>,
) -> Document {
    let mut doc = Document::new(width, height, ColorMode::Rgb, BitDepth::Eight);
    doc.composite
        .replace(PixelBuffer {
            width,
            height,
            channels: 3,
            data: rgb.into(),
        })
        .unwrap();
    doc.source.set_encoding(Some(mode), None).unwrap();
    doc.source
        .set_native(
            None,
            Some(SourcePlanes {
                depth: BitDepth::Eight,
                width,
                height,
                samples: Samples::U8(plates.into()),
            }),
        )
        .unwrap();
    doc
}

/// Counts of `plane` that are non-zero, as `(level, count)`.
fn occupied(bins: &Bins, plane: usize) -> Vec<(usize, u64)> {
    bins.planes[plane]
        .iter()
        .enumerate()
        .filter(|(_, &c)| c > 0)
        .map(|(i, &c)| (i, c))
        .collect()
}

fn split(levels: usize, low: usize, high: usize, each: u64) -> Vec<u64> {
    let mut bins = vec![0; levels];
    bins[low] += each;
    bins[high] += each;
    bins
}

#[test]
fn histogram_luminosity_uses_rec601_luma() {
    let doc = filled(4, 4, (200, 100, 50));
    let bins = run(&doc, &request(Source::EntireImage, None, true, 0));
    let luma = usize::from(rec601_luma(200, 100, 50));
    assert_eq!(occupied(&bins, LUMA), vec![(luma, 16)]);
    assert_eq!(occupied(&bins, RED), vec![(200, 16)]);
    assert_eq!(bins.pixels, 16);
}

#[test]
fn histogram_bins_extra_channels() {
    let mut doc = filled(2, 2, (10, 10, 10));
    doc.channels.push(Channel {
        id: 0,
        data: vec![128; 4].into(),
    });
    let bins = run(&doc, &request(Source::EntireImage, None, true, 0));
    assert_eq!(bins.planes.len(), COLOR_PLANES + 1);
    assert_eq!(occupied(&bins, COLOR_PLANES), vec![(128, 4)]);
    let encoded = bins.encode();
    assert_eq!(&encoded[..5], &[256, 1, 4, 1, 0]);
    assert_eq!(encoded.len(), 5 + 5 * 256);
}

#[test]
fn histogram_stats_whole_channel() {
    let s = stats(&split(256, 0, 200, 50), 1.0, Pointer::None);
    assert!((s.mean - 100.0).abs() < 1e-9);
    assert!((s.std_dev - 100.0).abs() < 1e-9);
    assert_eq!(s.median, 0.0);
    assert_eq!(s.pixels, 100.0);
    let rgb = stats(&split(256, 0, 200, 150), 3.0, Pointer::None);
    assert_eq!(rgb.pixels, 100.0, "the RGB composite reports pixels");
}

#[test]
fn histogram_stats_at_level() {
    let s = stats(&split(256, 0, 200, 50), 1.0, Pointer::Level(200));
    assert_eq!(s.count, 50.0);
    assert!((s.percentile - 100.0).abs() < 1e-9);
    let low = stats(&split(256, 0, 200, 50), 1.0, Pointer::Level(0));
    assert!((low.percentile - 50.0).abs() < 1e-9);
}

#[test]
fn histogram_stats_range_normalizes() {
    let mut bins = vec![0; 256];
    bins[5] = 10;
    bins[10] = 20;
    bins[220] = 30;
    bins[230] = 40;
    let pointer = Pointer::from_ends(220, 10);
    assert_eq!(pointer, Pointer::Range(10, 220));
    let s = stats(&bins, 1.0, pointer);
    assert_eq!(s.count, 50.0);
    assert!((s.percentile - 50.0).abs() < 1e-9);
    assert_eq!(Pointer::from_ends(-1, 3), Pointer::None);
    assert_eq!(Pointer::from_ends(7, 7), Pointer::Level(7));
}

#[test]
fn histogram_stats_empty_is_zero() {
    for pointer in [Pointer::None, Pointer::Level(4), Pointer::Range(0, 255)] {
        let s = stats(&[0; 256], 3.0, pointer);
        for value in [s.mean, s.std_dev, s.median, s.pixels, s.count, s.percentile] {
            assert_eq!(value, 0.0);
        }
    }
    let mut doc = Document::new(3, 3, ColorMode::Rgb, BitDepth::Eight);
    let mut layer = pixel_layer("clear", 3, 3, (90, 90, 90));
    for channel in layer.channels_mut() {
        if channel.id == -1 {
            channel.data = vec![0; 9].into();
        }
    }
    doc.layers.push(layer).unwrap();
    let bins = run(&doc, &request(Source::EntireImage, None, true, 0));
    assert_eq!(bins.pixels, 0);
}

#[test]
fn histogram_selected_layer_source() {
    let mut doc = filled(4, 4, (255, 255, 255));
    doc.layers
        .push(pixel_layer("black", 4, 4, (0, 0, 0)))
        .unwrap();
    let layer = run(&doc, &request(Source::SelectedLayer, Some("0"), true, 0));
    assert_eq!(occupied(&layer, RED), vec![(255, 16)]);
    let entire = run(&doc, &request(Source::EntireImage, Some("0"), true, 0));
    assert_eq!(occupied(&entire, RED), vec![(0, 16)]);
}

#[test]
fn histogram_adjustment_composite_source() {
    let mut doc = filled(4, 4, (255, 255, 255));
    doc.layers
        .push(adjustment_layer("invert", None).unwrap())
        .unwrap();
    doc.layers
        .push(pixel_layer("top", 4, 4, (90, 90, 90)))
        .unwrap();
    let composite = run(
        &doc,
        &request(Source::AdjustmentComposite, Some("1"), true, 0),
    );
    assert_eq!(occupied(&composite, RED), vec![(0, 16)]);
    let entire = run(&doc, &request(Source::EntireImage, Some("1"), true, 0));
    assert_eq!(occupied(&entire, RED), vec![(90, 16)]);
    let fallback = run(
        &doc,
        &request(Source::AdjustmentComposite, Some("2"), true, 0),
    );
    assert_eq!(
        occupied(&fallback, RED),
        vec![(90, 16)],
        "a pixel layer has no adjustment composite: the entire image"
    );
}

#[test]
fn histogram_cmyk_source_plates() {
    let plates = vec![
        10, 20, 30, 40, // cyan
        50, 60, 70, 80, // magenta
        90, 100, 110, 120, // yellow
        130, 140, 150, 160, // black
    ];
    let rgb = pictura_codec::cmyk_to_rgb(&plates);
    let doc = source_mode_doc(ColorMode::Cmyk, plates, rgb.clone());
    let bins = run(&doc, &request(Source::EntireImage, None, true, 0));
    assert_eq!(bins.planes.len(), 5);
    assert_eq!(occupied(&bins, 0), vec![(10, 1), (20, 1), (30, 1), (40, 1)]);
    assert_eq!(occupied(&bins, 1), vec![(50, 1), (60, 1), (70, 1), (80, 1)]);
    assert_eq!(
        occupied(&bins, 2),
        vec![(90, 1), (100, 1), (110, 1), (120, 1)]
    );
    assert_eq!(
        occupied(&bins, 3),
        vec![(130, 1), (140, 1), (150, 1), (160, 1)]
    );
    let expected_luma: Vec<(usize, u64)> = {
        let mut counts = vec![0u64; 256];
        for i in 0..4 {
            let luma = usize::from(rec601_luma(rgb[i], rgb[4 + i], rgb[8 + i]));
            counts[luma] += 1;
        }
        counts
            .into_iter()
            .enumerate()
            .filter(|(_, c)| *c > 0)
            .collect()
    };
    assert_eq!(occupied(&bins, 4), expected_luma);
    assert_eq!(bins.pixels, 4);
    let encoded = bins.encode();
    assert_eq!(&encoded[..5], &[256, 0, 4, 1, 0]);
    assert_eq!(encoded.len(), 5 + 5 * 256);
}

#[test]
fn histogram_lab_source_plates() {
    let plates = vec![
        100, 110, 120, 130, // lightness
        128, 120, 140, 160, // a
        130, 110, 90, 70, // b
    ];
    let rgb = pictura_codec::lab_to_rgb(&plates);
    let doc = source_mode_doc(ColorMode::Lab, plates, rgb);
    let bins = run(&doc, &request(Source::EntireImage, None, true, 0));
    assert_eq!(bins.planes.len(), 3);
    assert_eq!(
        occupied(&bins, 0),
        vec![(100, 1), (110, 1), (120, 1), (130, 1)]
    );
    assert_eq!(
        occupied(&bins, 1),
        vec![(120, 1), (128, 1), (140, 1), (160, 1)]
    );
    assert_eq!(
        occupied(&bins, 2),
        vec![(70, 1), (90, 1), (110, 1), (130, 1)]
    );
    assert_eq!(bins.pixels, 4);
    let encoded = bins.encode();
    assert_eq!(&encoded[..5], &[256, 0, 4, 1, 0]);
    assert_eq!(encoded.len(), 5 + 3 * 256);
}

#[test]
fn histogram_cmyk_converted_document_uses_retained_plates() {
    let mut doc = filled(4, 4, (30, 120, 220));
    let profile = pictura_codec::Profile::coated_cmyk();
    pictura_render::convert_mode_with_profiles(
        &mut doc,
        ColorMode::Cmyk,
        Some(&profile),
        None,
        pictura_codec::ConversionOptions {
            dither: false,
            ..pictura_codec::ConversionOptions::default()
        },
    )
    .unwrap();
    let Samples::U8(values) = &doc.source.planes().as_ref().unwrap().samples else {
        panic!("expected an 8-bit CMYK store");
    };
    let planes = values.as_slice();
    let bins = run(&doc, &request(Source::EntireImage, None, true, 0));
    for c in 0..4 {
        let mut counts = vec![0u64; 256];
        for &v in &planes[c * 16..(c + 1) * 16] {
            counts[usize::from(v)] += 1;
        }
        let expected: Vec<(usize, u64)> = counts
            .into_iter()
            .enumerate()
            .filter(|(_, count)| *count > 0)
            .collect();
        assert_eq!(occupied(&bins, c), expected, "CMYK plate {c}");
    }
}

#[test]
fn histogram_cmyk_stale_plates_follow_working_rgb() {
    let stale = vec![0u8; 4 * 4];
    let rgb = pictura_codec::cmyk_to_rgb(&stale);
    let mut doc = source_mode_doc(ColorMode::Cmyk, stale, rgb);
    let working = [vec![10u8; 4], vec![20u8; 4], vec![30u8; 4]].concat();
    doc.composite
        .replace(PixelBuffer {
            width: 2,
            height: 2,
            channels: 3,
            data: working.into(),
        })
        .unwrap();
    let bins = run(&doc, &request(Source::EntireImage, None, true, 0));
    assert_eq!(occupied(&bins, 0), vec![(10, 4)]);
    assert_eq!(occupied(&bins, 1), vec![(20, 4)]);
    assert_eq!(occupied(&bins, 2), vec![(30, 4)]);
    assert_eq!(occupied(&bins, 3), vec![(255, 4)]);
}

#[test]
fn histogram_cmyk_cached_level_uses_retained_plates() {
    let plates: Vec<u8> = (0..64).map(|i| (10 + i * 3) as u8).collect();
    let rgb = pictura_codec::cmyk_to_rgb(&plates);
    let doc = source_mode_doc_sized(4, 4, ColorMode::Cmyk, plates, rgb);
    let bins = run(&doc, &request(Source::EntireImage, None, false, 1));
    assert_eq!(bins.pixels, 4);
    assert_eq!(bins.cache_level, 2);
    let reduced = plates::retained_u8(&doc, ColorMode::Cmyk, 1).expect("retained plates");
    for c in 0..4 {
        let mut counts = vec![0u64; 256];
        for &v in &reduced[c * 4..(c + 1) * 4] {
            counts[usize::from(v)] += 1;
        }
        let expected: Vec<(usize, u64)> = counts
            .into_iter()
            .enumerate()
            .filter(|(_, count)| *count > 0)
            .collect();
        assert_eq!(occupied(&bins, c), expected, "cached CMYK plate {c}");
    }
}

#[test]
fn histogram_cmyk_retained_sixteen_bit_plates() {
    let p8: Vec<u8> = vec![
        10, 20, 30, 40, // cyan
        50, 60, 70, 80, // magenta
        90, 100, 110, 120, // yellow
        130, 140, 150, 160, // black
    ];
    let rgb = pictura_codec::cmyk_to_rgb(&p8);
    let plates16: Vec<u16> = p8.iter().map(|&v| u16::from(v) * 257).collect();
    let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Sixteen);
    doc.composite
        .replace(PixelBuffer {
            width: 2,
            height: 2,
            channels: 3,
            data: rgb.into(),
        })
        .unwrap();
    doc.source
        .set_encoding(Some(ColorMode::Cmyk), None)
        .unwrap();
    doc.source
        .set_native(
            Some(BitDepth::Sixteen),
            Some(SourcePlanes {
                depth: BitDepth::Sixteen,
                width: 2,
                height: 2,
                samples: Samples::U16(plates16.into()),
            }),
        )
        .unwrap();
    doc.layers
        .push(pixel_layer("fill", 2, 2, (100, 120, 140)))
        .unwrap();
    let bins = run(&doc, &request(Source::EntireImage, None, true, 0));
    assert_eq!(bins.planes.len(), 5);
    assert_eq!(bins.pixels, 4);
    for c in 0..4 {
        let expected: Vec<(usize, u64)> = (0..4)
            .map(|i| (usize::from(p8[c * 4 + i]) * 257, 1))
            .collect();
        assert_eq!(occupied(&bins, c), expected, "16-bit CMYK plate {c}");
    }
    let expected_luma = usize::from(luma16(100 * 257, 120 * 257, 140 * 257));
    assert_eq!(occupied(&bins, 4), vec![(expected_luma, 4)]);
}

#[test]
fn histogram_cmyk_retained_check_uses_icc_profile() {
    let plates: Vec<u8> = vec![
        10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160,
    ];
    let profile = pictura_codec::Profile::coated_cmyk();
    let options = pictura_codec::ConversionOptions {
        dither: false,
        ..pictura_codec::ConversionOptions::default()
    };
    let rgb = pictura_codec::cmyk_to_rgb_with_profile(&plates, &profile, options).unwrap();
    assert_ne!(
        rgb,
        pictura_codec::cmyk_to_rgb(&plates),
        "the profile must change the working RGB for this fixture"
    );
    let mut doc = source_mode_doc(ColorMode::Cmyk, plates, rgb);
    pictura_codec::assign_cmyk_profile(&mut doc, &profile);
    assert!(plates::retained_current(&doc, ColorMode::Cmyk));
}

#[test]
fn histogram_retained_check_is_exact_and_invalidates_on_edit() {
    let plates = vec![
        10, 20, 30, 40, // cyan
        50, 60, 70, 80, // magenta
        90, 100, 110, 120, // yellow
        130, 140, 150, 160, // black
    ];
    let rgb = pictura_codec::cmyk_to_rgb(&plates);
    let mut doc = source_mode_doc(ColorMode::Cmyk, plates, rgb.clone());
    assert!(plates::retained_current(&doc, ColorMode::Cmyk));
    let mut changed = rgb;
    changed[0] = changed[0].wrapping_add(1);
    doc.composite
        .replace(PixelBuffer {
            width: 2,
            height: 2,
            channels: 3,
            data: changed.into(),
        })
        .unwrap();
    assert!(!plates::retained_current(&doc, ColorMode::Cmyk));
}

#[test]
fn histogram_cache_levels_quarter_pixels() {
    let doc = filled(64, 64, (30, 60, 90));
    let totals: Vec<(u64, u8)> = (0..3)
        .map(|level| {
            let bins = run(
                &doc,
                &request(Source::SelectedLayer, Some("0"), false, level),
            );
            (bins.pixels, bins.cache_level)
        })
        .collect();
    assert_eq!(totals, vec![(4096, 1), (1024, 2), (256, 3)]);
    assert_eq!(cached_level(4096, 4096, 2), 1);
    assert_eq!(cached_level(4096, 2, 4), 0);
    assert_eq!(cached_level(4000, 4000, 4), 3);
}

#[test]
fn histogram_sixteen_bit_keeps_precision() {
    let n = 4;
    let mut samples = vec![0u16; 4 * n];
    for i in 0..n {
        let v = if i % 2 == 0 { 32768 } else { 32769 };
        samples[i] = v;
        samples[n + i] = v;
        samples[2 * n + i] = v;
        samples[3 * n + i] = 65535;
    }
    let mut bins = Bins::new(65536, 0, 1);
    bins.add_planar_u16(&samples);
    assert_eq!(bins.planes[RED].len(), 65536);
    assert_eq!(occupied(&bins, RED), vec![(32768, 2), (32769, 2)]);
    let s = stats(&bins.planes[RED], 1.0, Pointer::Level(128));
    assert!((s.mean - 32768.5 / 257.0).abs() < 1e-9);
    assert_eq!(s.count, 4.0, "both samples share display level 128");
    let mut widened = Bins::new(65536, 1, 1);
    widened.add_extra(0, &[255]);
    assert_eq!(occupied(&widened, COLOR_PLANES), vec![(65535, 1)]);
}

#[test]
fn histogram_thirty_two_bit_follows_preview_mapping() {
    let options = PreviewOptions::new(0, 1.0, 1.0).unwrap();
    let mut bins = Bins::new(256, 0, 1);
    bins.add_scene(&[[0.25, 0.25, 0.25, 1.0], [3.0, 3.0, 3.0, 1.0]], options);
    let half = (0.5f32 * 255.0).round() as usize;
    assert_eq!(occupied(&bins, RED), vec![(half, 1), (255, 1)]);
}

#[test]
fn histogram_non_finite_scene_values_are_clipped() {
    let mut bins = Bins::new(256, 0, 1);
    bins.add_scene(
        &[
            [f32::NAN, f32::NAN, f32::NAN, 1.0],
            [f32::INFINITY, f32::INFINITY, f32::INFINITY, 1.0],
            [0.5, 0.5, 0.5, f32::NAN],
        ],
        PreviewOptions::default(),
    );
    assert_eq!(occupied(&bins, RED), vec![(0, 1), (255, 1)]);
    let s = stats(&bins.planes[RED], 1.0, Pointer::Range(0, 255));
    for value in [s.mean, s.std_dev, s.median, s.pixels, s.count, s.percentile] {
        assert!(value.is_finite());
    }
}

#[test]
fn histogram_premultiplied_levels_are_unpremultiplied() {
    let mut bins = Bins::new(256, 0, 2);
    bins.add_premultiplied(&[100, 50, 0, 128, 9, 9, 9, 0]);
    assert_eq!(occupied(&bins, RED), vec![(199, 1)]);
    let mut planar = Bins::new(256, 0, 1);
    let buffer = PixelBuffer {
        width: 2,
        height: 1,
        channels: 4,
        data: vec![7, 8, 0, 0, 0, 0, 255, 0].into(),
    };
    planar.add_planar(&buffer);
    assert_eq!(occupied(&planar, RED), vec![(7, 1)]);
}

#[test]
fn histogram_read_encodes_original_planes() {
    let original = run(
        &filled(2, 2, (100, 100, 100)),
        &request(Source::EntireImage, None, true, 0),
    );
    let adjusted = run(
        &filled(2, 2, (200, 200, 200)),
        &request(Source::EntireImage, None, true, 0),
    );
    let read = super::compute::Read {
        adjusted,
        original: Some(original),
    };
    let encoded = read.encode();
    assert_eq!(&encoded[..5], &[256, 0, 4, 1, 1]);
    let plane = 256;
    let planes = 4;
    assert_eq!(encoded.len(), 5 + planes * plane * 2);
    assert_eq!(encoded[5 + 200], 4);
    assert_eq!(encoded[5 + 100], 0);
    let original_base = 5 + planes * plane;
    assert_eq!(encoded[original_base + 100], 4);
    assert_eq!(encoded[original_base + 200], 0);
}

#[test]
fn histogram_job_supersedes_older_ticket() {
    let mut job = HistogramJob::default();
    job.job.set_delay_for_test(200);
    let doc = filled(8, 8, (1, 2, 3));
    let first = request(Source::EntireImage, None, true, 0);
    assert!(job.job.start(doc.clone(), 0, move |doc, cancel, _| {
        Some(super::compute::Read {
            adjusted: compute(doc, &first, cancel)?,
            original: None,
        })
    }));
    assert!(
        job.job.running(),
        "the first start returns while its worker is held"
    );
    job.job.stop();
    job.job.discard();
    job.job.set_delay_for_test(0);
    let second = request(Source::EntireImage, None, true, 0);
    assert!(job.job.start(doc, 0, move |doc, cancel, _| {
        Some(super::compute::Read {
            adjusted: compute(doc, &second, cancel)?,
            original: None,
        })
    }));
    let started = Instant::now();
    while job.job.running() {
        assert!(started.elapsed() < Duration::from_secs(10));
        std::thread::yield_now();
    }
    match job.job.land(0) {
        crate::cxxqt_object::prepared_job::Landed::Ready(read) => {
            assert_eq!(read.adjusted.pixels, 64)
        }
        other => panic!("the second run lands: {other:?}"),
    }
}
