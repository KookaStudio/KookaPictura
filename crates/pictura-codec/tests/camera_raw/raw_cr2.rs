//! The vendor raw entry point and the Canon CR2 reader
//! (`codec/vendor-raw-containers`, #399) against synthetic CR2s written by
//! `tests/camera_raw/raw/cr2_builder.rs` (and NEFs for the dispatch), and, opt-in, real
//! camera files.

use pictura_codec::{
    demosaic, is_cr2_sraw, raw_ifd0_offset, read_dng, read_raw, sniff_raw, sniff_raw_ifd0,
    sniff_raw_prefix, DemosaicMethod, DngImage, ImageBudget, PsdError, RawFormat,
};

#[allow(dead_code)]
#[path = "dng/builder.rs"]
mod builder;
#[path = "raw/cr2_builder.rs"]
mod cr2_builder;
#[path = "dng/ljpeg_encode.rs"]
mod ljpeg_encode;
#[allow(dead_code)]
#[path = "raw/nef_builder.rs"]
mod nef_builder;
#[path = "raw/preview_phase.rs"]
mod preview_phase;

use builder::{dng, noise_plane, Codec, Options, Plane, Val};
use cr2_builder::{cr2, subsample, Cr2};
use nef_builder::{nef, Data, Nef};

fn read(bytes: &[u8]) -> Result<DngImage, PsdError> {
    read_raw(bytes, &ImageBudget::default())
}

fn scaled(v: u16, white: f64, black: f64) -> u16 {
    ((v as f64 - black) * 65535.0 / (white - black))
        .round()
        .clamp(0.0, 65535.0) as u16
}

fn plane_14bit() -> Plane {
    noise_plane(64, 20, 16383, 7)
}

#[test]
fn raw_containers_dispatch_by_signature() {
    let plane = noise_plane(32, 16, 4095, 3);
    let dng_bytes = dng(
        &plane,
        Options {
            codec: Codec::Ljpeg {
                bits: 12,
                predictor: 1,
                components: 2,
                restart: 0,
            },
            ..Options::default()
        },
    );
    assert_eq!(sniff_raw(&dng_bytes), Some(RawFormat::Dng));
    let via_raw = read(&dng_bytes).expect("DNG through read_raw");
    let direct = read_dng(&dng_bytes, &ImageBudget::default()).expect("DNG directly");
    assert_eq!(via_raw.samples, direct.samples);
    assert_eq!(via_raw.cfa, direct.cfa);

    let cr2_bytes = cr2(&Cr2::new(noise_plane(32, 16, 4095, 4), 12));
    assert_eq!(sniff_raw(&cr2_bytes), Some(RawFormat::Cr2));
    read(&cr2_bytes).expect("CR2 through read_raw");

    for be in [true, false] {
        let mut spec = Nef::new(noise_plane(32, 16, 16383, 6), 14, Data::Containers);
        spec.be = be;
        let nef_bytes = nef(&spec);
        assert_eq!(sniff_raw(&nef_bytes), Some(RawFormat::Nef));
        read(&nef_bytes).expect("NEF through read_raw");
    }
    for raw in [
        &dng_bytes,
        &cr2_bytes,
        &nef(&Nef::new(
            noise_plane(32, 16, 4095, 7),
            12,
            Data::Containers,
        )),
    ] {
        assert!(sniff_raw_prefix(raw));
    }

    let tiff = dng(
        &plane,
        Options {
            dng_version: false,
            ..Options::default()
        },
    );
    // A Nikon scanner TIFF: the make, but no SubIFDs.
    let nikon_tiff = dng(
        &plane,
        Options {
            dng_version: false,
            ifd0_tags: vec![(271, Val::Ascii("Nikon"))],
            ..Options::default()
        },
    );
    let png = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR".to_vec();
    for other in [tiff, nikon_tiff, png] {
        assert_eq!(sniff_raw(&other), None);
        assert!(!sniff_raw_prefix(&other));
        assert!(matches!(read(&other), Err(PsdError::Unsupported(_))));
    }
}

/// The prefix the application sniffs with.
const SNIFF_BYTES: usize = 256 * 1024;

/// A plane large enough that the builder's image chunk pushes IFD0 past the
/// sniff prefix.
fn large_plane(seed: u64) -> Plane {
    noise_plane(480, 320, 65535, seed)
}

#[test]
fn sniff_raw_ifd0_reads_a_past_prefix_dng() {
    let plane = large_plane(11);
    for big_endian in [false, true] {
        for bigtiff in [false, true] {
            let bytes = dng(
                &plane,
                Options {
                    big_endian,
                    bigtiff,
                    ..Options::default()
                },
            );
            assert_eq!(sniff_raw(&bytes), Some(RawFormat::Dng));
            let prefix = &bytes[..SNIFF_BYTES];
            assert!(!sniff_raw_prefix(prefix));
            let at = raw_ifd0_offset(prefix).expect("TIFF header");
            let window_at = at.saturating_sub(4096);
            assert!(sniff_raw_ifd0(
                prefix,
                at,
                window_at,
                &bytes[window_at as usize..]
            ));
        }
    }
}

#[test]
fn sniff_raw_ifd0_names_a_past_prefix_nef_arw() {
    let plane = large_plane(12);
    let cases = [
        (
            RawFormat::Nef,
            vec![
                (271, Val::Ascii("NIKON CORPORATION")),
                (330, Val::Long(vec![0])),
            ],
        ),
        (RawFormat::Arw, vec![(271, Val::Ascii("SONY"))]),
    ];
    for (format, tags) in cases {
        for big_endian in [false, true] {
            for bigtiff in [false, true] {
                let bytes = dng(
                    &plane,
                    Options {
                        dng_version: false,
                        ifd0_tags: tags.clone(),
                        big_endian,
                        bigtiff,
                        ..Options::default()
                    },
                );
                assert_eq!(sniff_raw(&bytes), Some(format));
                let prefix = &bytes[..SNIFF_BYTES];
                assert!(!sniff_raw_prefix(prefix));
                let at = raw_ifd0_offset(prefix).expect("TIFF header");
                let window_at = at.saturating_sub(4096);
                assert!(
                    sniff_raw_ifd0(prefix, at, window_at, &bytes[window_at as usize..]),
                    "{format:?}"
                );
            }
        }
    }

    let plain = dng(
        &plane,
        Options {
            dng_version: false,
            ..Options::default()
        },
    );
    let prefix = &plain[..SNIFF_BYTES];
    let at = raw_ifd0_offset(prefix).expect("TIFF header");
    let window_at = at.saturating_sub(4096);
    assert!(!sniff_raw_ifd0(
        prefix,
        at,
        window_at,
        &plain[window_at as usize..]
    ));
}

#[test]
fn sniff_raw_ifd0_reads_a_table_that_runs_past_the_prefix() {
    let plane = noise_plane(360, 320, 65535, 13);
    let tags: Vec<(u16, Val)> = (1000..4000u16)
        .map(|tag| (tag, Val::Long(vec![0])))
        .collect();
    let bytes = dng(
        &plane,
        Options {
            ifd0_tags: tags,
            ..Options::default()
        },
    );
    assert_eq!(sniff_raw(&bytes), Some(RawFormat::Dng));
    let prefix = &bytes[..SNIFF_BYTES];
    assert!(!sniff_raw_prefix(prefix));
    let at = raw_ifd0_offset(prefix).expect("TIFF header");
    assert!(at < SNIFF_BYTES as u64, "IFD0 starts inside the prefix");
    let window_at = at.saturating_sub(64 * 1024);
    let end = (at + 64 * 1024).min(bytes.len() as u64);
    assert!(sniff_raw_ifd0(
        prefix,
        at,
        window_at,
        &bytes[window_at as usize..end as usize]
    ));
}

#[test]
fn sliced_cr2_decodes_exactly() {
    let plane = plane_14bit();
    let expected: Vec<u16> = plane
        .samples
        .iter()
        .map(|&v| scaled(v, 16383.0, 0.0))
        .collect();
    let mut spec = Cr2::new(plane, 14);
    spec.slices = Some([2, 24, 16]);
    let image = read(&cr2(&spec)).expect("sliced CR2 reads");
    assert_eq!((image.width, image.height), (64, 20));
    assert_eq!(image.samples, expected);
}

#[test]
fn frame_rows_holding_two_sensor_rows_decode() {
    let plane = plane_14bit();
    let expected: Vec<u16> = plane
        .samples
        .iter()
        .map(|&v| scaled(v, 16383.0, 0.0))
        .collect();
    let mut spec = Cr2::new(plane, 14);
    spec.components = 4;
    spec.rows_per_frame_row = 2;
    spec.slices = Some([1, 32, 32]);
    let image = read(&cr2(&spec)).expect("two sensor rows per frame row");
    assert_eq!((image.width, image.height), (64, 20));
    assert_eq!(image.samples, expected);
}

#[test]
fn unsliced_component_counts_agree() {
    let expected: Vec<u16> = plane_14bit()
        .samples
        .iter()
        .map(|&v| scaled(v, 16383.0, 0.0))
        .collect();
    for components in [1, 2, 4] {
        let mut spec = Cr2::new(plane_14bit(), 14);
        spec.components = components;
        let image = read(&cr2(&spec)).unwrap_or_else(|e| panic!("{components}: {e}"));
        assert_eq!(image.samples, expected, "{components} components");
    }
}

#[test]
fn cr2_variants_are_refused() {
    let mut small = cr2(&Cr2::new(plane_14bit(), 14));
    subsample(&mut small);
    assert!(
        matches!(read(&small), Err(PsdError::Unsupported(_))),
        "{:?}",
        read(&small).err()
    );

    let mut spec = Cr2::new(plane_14bit(), 14);
    spec.compression = 1;
    assert!(matches!(read(&cr2(&spec)), Err(PsdError::Unsupported(_))));
}

#[test]
fn masked_border_sets_the_black() {
    let (w, h, left, top) = (48usize, 24usize, 8usize, 4usize);
    let blacks = [100u16, 200, 300, 400];
    let active = noise_plane(w, h, 3595, 11);
    let mut samples = vec![0u16; w * h];
    for y in 0..h {
        for x in 0..w {
            samples[y * w + x] = if x < left {
                let phase = ((y as isize - top as isize).rem_euclid(2) * 2
                    + (x as isize - left as isize).rem_euclid(2))
                    as usize;
                blacks[phase]
            } else {
                active.samples[y * w + x] + 500
            };
        }
    }
    let plane = Plane {
        width: w,
        height: h,
        samples: samples.clone(),
    };
    let mut spec = Cr2::new(plane, 12);
    spec.active = Some([left as u16, top as u16, (w - 1) as u16, (h - 1) as u16]);
    let image = read(&cr2(&spec)).expect("masked CR2 reads");
    assert_eq!((image.width, image.height), (w - left, h - top));
    for y in 0..image.height {
        for x in 0..image.width {
            let black = blacks[(y % 2) * 2 + x % 2] as f64;
            let v = samples[(y + top) * w + x + left];
            assert_eq!(
                image.samples[y * image.width + x],
                scaled(v, 4095.0, black),
                "({x}, {y})"
            );
        }
    }
}

#[test]
fn cr2_reports_camera_tags() {
    let mut spec = Cr2::new(noise_plane(40, 24, 4095, 5), 12);
    spec.active = Some([4, 2, 39, 23]);
    spec.ifd0_tags = vec![
        (271, Val::Ascii("Canon")),
        (272, Val::Ascii("Canon EOS Synthetic")),
        (274, Val::Short(vec![6])),
    ];
    let image = read(&cr2(&spec)).expect("tagged CR2 reads");
    assert_eq!(image.make.as_deref(), Some("Canon"));
    assert_eq!(image.model.as_deref(), Some("Canon EOS Synthetic"));
    assert_eq!(image.orientation, 6);
    assert_eq!((image.cfa.width, image.cfa.height), (2, 2));
    assert_eq!(image.cfa.colors, vec![0, 1, 1, 2]);
    let crop = image.default_crop;
    assert_eq!(
        (crop.x, crop.y, crop.width, crop.height),
        (0.0, 0.0, 36.0, 22.0)
    );
    assert_eq!(image.color, Default::default());
    let rgb = demosaic(&image, DemosaicMethod::Ahd, &ImageBudget::default())
        .expect("the demosaic takes a CR2");
    assert_eq!((rgb.width, rgb.height), (36, 22));

    // RGGB sits at the sensor corner: an odd top or left shifts the phase.
    for (left, top, colors) in [
        (5, 2, [1, 0, 2, 1]),
        (4, 3, [1, 2, 0, 1]),
        (5, 3, [2, 1, 1, 0]),
    ] {
        let mut spec = Cr2::new(noise_plane(40, 24, 4095, 5), 12);
        spec.active = Some([left, top, 39, 23]);
        let image = read(&cr2(&spec)).expect("offset CR2 reads");
        assert_eq!(image.cfa.colors, colors, "active corner {left}, {top}");
    }
}

#[test]
fn cr2_18mp_plane_takes_its_phase() {
    let flat = |width: usize, height: usize| Plane {
        width,
        height,
        samples: vec![512; width * height],
    };
    for (plane, active, colors) in [
        (flat(5344, 3516), [152, 56, 5335, 3511], [1, 2, 0, 1]),
        (flat(5344, 3516), [153, 56, 5335, 3511], [2, 1, 1, 0]),
        // The EOS 7D's plane (#1865).
        (flat(5360, 3516), [168, 56, 5351, 3511], [1, 2, 0, 1]),
        (flat(5280, 3528), [84, 64, 5267, 3519], [0, 1, 1, 2]),
    ] {
        let size = (plane.width, plane.height);
        let mut spec = Cr2::new(plane, 14);
        spec.active = Some(active);
        let image = read(&cr2(&spec)).expect("full-size CR2 reads");
        assert_eq!(image.cfa.colors, colors, "{size:?} active {active:?}");
    }
}

#[test]
fn hostile_cr2s_fail_cleanly() {
    let valid = cr2(&Cr2::new(noise_plane(32, 8, 4095, 9), 12));
    read(&valid).expect("the uncut file reads");
    for len in 0..valid.len() {
        assert!(read(&valid[..len]).is_err(), "prefix of {len} bytes");
    }

    let mut spec = Cr2::new(plane_14bit(), 14);
    spec.slices = Some([2, 24, 16]);
    let mut bytes = cr2(&spec);
    // Rewrite the last slice width (16 → 8) in place: 2·24 + 8 ≠ 64.
    let tag = bytes
        .windows(4)
        .position(|w| w == [0x40, 0xC6, 3, 0])
        .expect("slice tag");
    let at = u32::from_le_bytes(bytes[tag + 8..tag + 12].try_into().unwrap()) as usize;
    bytes[at + 4..at + 6].copy_from_slice(&8u16.to_le_bytes());
    assert!(read(&bytes).is_err(), "slices that miss the width");

    let mut spec = Cr2::new(plane_14bit(), 14);
    spec.active = Some([0, 0, 70, 19]);
    assert!(read(&cr2(&spec)).is_err(), "active area past the plane");

    let small = ImageBudget {
        max_dimension: 32,
        ..ImageBudget::default()
    };
    assert!(
        read_raw(&cr2(&Cr2::new(plane_14bit(), 14)), &small).is_err(),
        "wider than the budget"
    );
}

#[test]
fn cr2_corpus_reads_when_present() {
    let Some(root) = std::env::var_os("PICTURA_RAW_CORPUS") else {
        return;
    };
    let mut seen = 0;
    for entry in std::fs::read_dir(&root).expect("corpus directory") {
        let path = entry.expect("corpus entry").path();
        let is_cr2 = path
            .extension()
            .is_some_and(|e| e.eq_ignore_ascii_case("cr2"));
        if !is_cr2 {
            continue;
        }
        let bytes = std::fs::read(&path).unwrap_or_else(|e| panic!("{}: {e}", path.display()));
        assert_eq!(
            sniff_raw(&bytes),
            Some(RawFormat::Cr2),
            "{}",
            path.display()
        );
        // Small raws have no plane; `raw_cr2_sraw` reads them.
        if is_cr2_sraw(&bytes) {
            continue;
        }
        let image = read(&bytes).unwrap_or_else(|e| panic!("{}: {e}", path.display()));
        let first = image.samples[0];
        assert!(
            image.samples.iter().any(|&v| v != first),
            "{} is flat",
            path.display()
        );
        // Per 2×2 position: the two greens of a correct phase have nearly
        // equal means; clipped counts how many samples reach 65535.
        let mut sum = [0f64; 4];
        let mut n = [0f64; 4];
        for (i, &v) in image.samples.iter().enumerate() {
            let p = (i / image.width % 2) * 2 + i % image.width % 2;
            sum[p] += v as f64;
            n[p] += 1.0;
        }
        let means: Vec<u32> = (0..4).map(|p| (sum[p] / n[p]) as u32).collect();
        let greens: Vec<f64> = (0..4)
            .filter(|&p| image.cfa.colors[p] == 1)
            .map(|p| sum[p] / n[p])
            .collect();
        assert!(
            (greens[0] - greens[1]).abs() <= 0.05 * greens[0].max(greens[1]),
            "{}: the reported green positions disagree, {means:?}",
            path.display()
        );
        // Green means cannot tell R from B; the camera's preview can.
        match preview_phase::ifd0_strip(&bytes).and_then(|jpeg| {
            preview_phase::best_phase(&image.samples, image.width, image.height, jpeg)
        }) {
            Some(best) => assert_eq!(
                image.cfa.colors,
                best,
                "{}: the preview prefers another phase",
                path.display()
            ),
            None => eprintln!("{}: no preview of the plane's orientation", path.display()),
        }
        let max = image.samples.iter().copied().max().unwrap_or(0);
        let clipped = image.samples.iter().filter(|&&v| v == 65535).count();
        eprintln!(
            "{}: {} × {} {:?} phase means {means:?} max {max} clipped {clipped}",
            path.display(),
            image.width,
            image.height,
            image.model
        );
        seen += 1;
    }
    assert!(seen > 0, "PICTURA_RAW_CORPUS holds no .CR2 file");
}

/// Colour data of `len` entries, `version` in entry 0 and `levels` at `at`.
fn color_data(len: usize, version: i16, at: usize, levels: [u16; 4]) -> Vec<u16> {
    let mut data = vec![7u16; len];
    data[0] = version as u16;
    data[at..at + 4].copy_from_slice(&levels);
    data
}

fn as_shot(data: Vec<u16>) -> Option<[f64; 3]> {
    as_shot_typed(data, 3)
}

/// The as-shot neutral of colour data written as TIFF type `typ`.
fn as_shot_typed(data: Vec<u16>, typ: u16) -> Option<[f64; 3]> {
    let mut spec = Cr2::new(noise_plane(32, 16, 4095, 4), 12);
    spec.color_data = Some(data);
    spec.color_data_type = typ;
    read(&cr2(&spec))
        .expect("CR2 with colour data reads")
        .color
        .as_shot_neutral
}

#[test]
fn cr2_as_shot_neutral_by_layout() {
    let levels = [2000, 1000, 1024, 1500];
    let want = [1012.0 / 2000.0, 1.0, 1012.0 / 1500.0];
    let mut layouts = vec![(582, 1164, 25), (653, 886, 34)];
    for (version, at) in [
        (1, 63),
        (6, 63),
        (10, 63),
        (15, 63),
        (17, 71),
        (-3, 71),
        (-4, 71),
        (33, 85),
        (48, 105),
    ] {
        layouts.push((1400, version, at));
    }
    for (len, version, at) in layouts {
        let got = as_shot(color_data(len, version, at, levels))
            .unwrap_or_else(|| panic!("{len} entries, version {version}: no neutral"));
        for (g, w) in got.iter().zip(want) {
            assert!(
                (g - w).abs() <= 1e-9,
                "{len} entries, version {version}: {got:?}"
            );
        }
    }
}

#[test]
fn unusable_colour_data_leaves_no_neutral() {
    let levels = [2000, 1000, 1024, 1500];
    for data in [
        color_data(1400, 25, 63, levels),
        color_data(40, 10, 0, [10, 1000, 1024, 1500]),
        color_data(1400, 10, 63, [0, 1000, 1024, 1500]),
    ] {
        assert_eq!(as_shot(data), None);
    }
    assert_eq!(as_shot_typed(color_data(1400, 10, 63, levels), 4), None);
    assert_eq!(as_shot_typed(color_data(1400, -4, 71, levels), 1), None);
}

#[test]
fn cr2_colour_data_as_bytes() {
    let got = as_shot_typed(color_data(1400, -4, 71, [2000, 1000, 1024, 1500]), 7)
        .expect("colour data stored as bytes gives a neutral");
    let want = [1012.0 / 2000.0, 1.0, 1012.0 / 1500.0];
    for (g, w) in got.iter().zip(want) {
        assert!((g - w).abs() <= 1e-9, "{got:?}");
    }
}

/// Canon files store clipped photosites at the precision ceiling, above the
/// white levels the colour data records (#1587), so those levels are ignored.
#[test]
fn colour_data_white_levels_leave_cr2_samples() {
    let mut data = color_data(1602, 15, 63, [2000, 1000, 1024, 1500]);
    data[0x30e] = 4000;
    data[0x30f] = 4500;
    let mut spec = Cr2::new(plane_14bit(), 14);
    let plain = read(&cr2(&spec)).expect("CR2 without colour data reads");
    spec.color_data = Some(data);
    let image = read(&cr2(&spec)).expect("CR2 with white levels reads");
    assert!(image.color.as_shot_neutral.is_some());
    assert_eq!(image.samples, plain.samples);
    assert!(image.samples.iter().any(|&v| v > 20000 && v < 65535));
}
