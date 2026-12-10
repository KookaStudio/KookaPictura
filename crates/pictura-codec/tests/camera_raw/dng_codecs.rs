//! Deflate, PackBits and lossy-JPEG DNGs, floating-point samples and non-RGB
//! CFAs (`codec/dng-raw-reader`, #1796), against synthetic DNGs from
//! `tests/camera_raw/dng/builder.rs` (whose encoders share no code with the
//! reader) and, opt-in, files downloaded from raw.pixls.us (CC0).

use pictura_codec::{read_dng, read_linear_dng, DngImage, ImageBudget, LinearDng, PsdError};

#[allow(dead_code)]
#[path = "dng/builder.rs"]
mod builder;
#[allow(dead_code)]
#[path = "dng/ljpeg_encode.rs"]
mod ljpeg_encode;

use builder::{
    dng, float_rounded, noise_plane, packbits, write_tiff, zlib, Codec, IfdSpec, Options, Plane,
    Val,
};

const LINEAR_RAW: u16 = 34892;

fn read(bytes: &[u8]) -> Result<DngImage, PsdError> {
    read_dng(bytes, &ImageBudget::default())
}

fn read_linear(bytes: &[u8]) -> Result<LinearDng, PsdError> {
    read_linear_dng(bytes, &ImageBudget::default())
}

/// A linear DNG `width` pixels wide over `plane`'s `width × 3` samples a row.
fn linear(plane: &Plane, width: usize, bits: u16, mut opts: Options) -> Vec<u8> {
    let mut tags = vec![
        (256, Val::Long(vec![width as u32])),
        (258, Val::Short(vec![bits; 3])),
        (262, Val::Short(vec![LINEAR_RAW])),
        (277, Val::Short(vec![3])),
    ];
    if let Some((tw, _)) = opts.tile {
        tags.push((322, Val::Long(vec![(tw / 3) as u32])));
    }
    tags.append(&mut opts.raw_tags);
    opts.raw_tags = tags;
    dng(plane, opts)
}

fn uncompressed(plane: &Plane, bits: u16) -> Vec<u16> {
    read(&dng(
        plane,
        Options {
            codec: Codec::Raw { bits },
            ..Options::default()
        },
    ))
    .expect("reference reads")
    .samples
}

// dng_deflate
#[test]
fn deflate_predictors_match_uncompressed() {
    let plane = noise_plane(70, 50, 65535, 11);
    let reference = uncompressed(&plane, 16);
    for (predictor, stride) in [(1, 0), (2, 1), (34892, 2), (34893, 4)] {
        let bytes = dng(
            &plane,
            Options {
                codec: Codec::Deflate {
                    bits: 16,
                    predictor,
                    stride,
                },
                tile: Some((32, 16)),
                ..Options::default()
            },
        );
        let image = read(&bytes).unwrap_or_else(|e| panic!("predictor {predictor}: {e}"));
        assert_eq!(image.samples, reference, "predictor {predictor}");
    }
    let plane = noise_plane(37, 9, 255, 3);
    let reference = uncompressed(&plane, 8);
    let bytes = dng(
        &plane,
        Options {
            codec: Codec::Deflate {
                bits: 8,
                predictor: 2,
                stride: 1,
            },
            rows_per_strip: Some(4),
            ..Options::default()
        },
    );
    assert_eq!(read(&bytes).expect("8-bit deflate").samples, reference);
}

// dng_packbits
#[test]
fn packbits_strips_match_uncompressed() {
    let mut plane = noise_plane(40, 20, 65535, 5);
    // Flat runs, so the stream holds repeat packets as well as literals.
    plane.samples[100..180].fill(4096);
    let reference = uncompressed(&plane, 16);
    for big_endian in [false, true] {
        let bytes = dng(
            &plane,
            Options {
                codec: Codec::PackBits { bits: 16 },
                rows_per_strip: Some(7),
                big_endian,
                ..Options::default()
            },
        );
        let image = read(&bytes).unwrap_or_else(|e| panic!("big endian {big_endian}: {e}"));
        assert_eq!(image.samples, reference, "big endian {big_endian}");
    }
    let plane = noise_plane(37, 9, 4095, 6);
    let reference = uncompressed(&plane, 12);
    let bytes = dng(
        &plane,
        Options {
            codec: Codec::PackBits { bits: 12 },
            rows_per_strip: Some(4),
            ..Options::default()
        },
    );
    assert_eq!(read(&bytes).expect("12-bit PackBits").samples, reference);
}

// dng_linear_deflate
#[test]
fn linear_deflate_and_packbits_match() {
    let plane = noise_plane(20 * 3, 12, 65535, 8);
    let reference = read_linear(&linear(&plane, 20, 16, Options::default()))
        .expect("reference reads")
        .camera;
    let deflate = linear(
        &plane,
        20,
        16,
        Options {
            codec: Codec::Deflate {
                bits: 16,
                predictor: 2,
                stride: 3,
            },
            tile: Some((16 * 3, 16)),
            ..Options::default()
        },
    );
    let packed = linear(
        &plane,
        20,
        16,
        Options {
            codec: Codec::PackBits { bits: 16 },
            rows_per_strip: Some(5),
            ..Options::default()
        },
    );
    assert_eq!(read_linear(&deflate).expect("deflate").camera, reference);
    assert_eq!(read_linear(&packed).expect("PackBits").camera, reference);
}

/// A plane whose samples index a 0–1 ramp of `n` floats.
fn ramp(width: usize, height: usize) -> (Plane, Vec<f32>) {
    let n = width * height;
    let floats = (0..n).map(|i| i as f32 / (n - 1) as f32).collect();
    let plane = Plane {
        width,
        height,
        samples: (0..n as u16).collect(),
    };
    (plane, floats)
}

fn expected_float(v: f32, bits: u16) -> u16 {
    (float_rounded(v, bits) as f64 * 65535.0)
        .round()
        .clamp(0.0, 65535.0) as u16
}

// dng_float
#[test]
fn float_depths_and_predictors_decode() {
    let (plane, floats) = ramp(24, 10);
    let cases = [
        (32, 1, 0, false, false, None),
        (32, 1, 0, false, true, None),
        (32, 3, 1, true, false, Some((16, 16))),
        (32, 34894, 2, true, true, Some((16, 16))),
        (16, 34895, 4, true, false, Some((16, 8))),
        (24, 34895, 4, true, false, None),
    ];
    for (bits, predictor, stride, deflate, big_endian, tile) in cases {
        let bytes = dng(
            &plane,
            Options {
                codec: Codec::Float {
                    bits,
                    predictor,
                    stride,
                    deflate,
                },
                tile,
                big_endian,
                floats: floats.clone(),
                ..Options::default()
            },
        );
        let name = format!("{bits}-bit predictor {predictor} big-endian {big_endian}");
        let image = read(&bytes).unwrap_or_else(|e| panic!("{name}: {e}"));
        let expected: Vec<u16> = floats.iter().map(|&v| expected_float(v, bits)).collect();
        assert_eq!(image.samples, expected, "{name}");
    }

    let (plane, floats) = ramp(8 * 3, 10);
    let bytes = linear(
        &plane,
        8,
        32,
        Options {
            codec: Codec::Float {
                bits: 32,
                predictor: 3,
                stride: 3,
                deflate: true,
            },
            raw_tags: vec![(339, Val::Short(vec![3, 3, 3]))],
            floats: floats.clone(),
            ..Options::default()
        },
    );
    let camera = read_linear(&bytes).expect("linear float").camera;
    let expected: Vec<u16> = floats.iter().map(|&v| expected_float(v, 32)).collect();
    assert_eq!(camera.rgb, expected);
}

// dng_float_clip
#[test]
fn float_values_clip_at_white() {
    let floats = vec![-0.5, 0.25, 1.0, 3.0, f32::NAN];
    let plane = Plane {
        width: 5,
        height: 2,
        samples: vec![0, 1, 2, 3, 4, 0, 1, 2, 3, 4],
    };
    let float = |raw_tags| {
        dng(
            &plane,
            Options {
                codec: Codec::Float {
                    bits: 32,
                    predictor: 1,
                    stride: 0,
                    deflate: false,
                },
                floats: floats.clone(),
                raw_tags,
                ..Options::default()
            },
        )
    };
    let plain = read(&float(Vec::new())).expect("default white");
    assert_eq!(&plain.samples[..5], &[0, 16384, 65535, 65535, 0]);
    let levelled = read(&float(vec![
        (50714, Val::Short(vec![1])),
        (50717, Val::Short(vec![4])),
    ]))
    .expect("white 4");
    assert_eq!(&levelled.samples[..5], &[0, 0, 0, 43690, 0]);
}

/// The lossy test's table: 8-bit codes to 16-bit linear through gamma 2.2.
fn gamma_table() -> Vec<u16> {
    (0..256)
        .map(|i| (65535.0 * (i as f64 / 255.0).powf(2.2)).round() as u16)
        .collect()
}

// dng_lossy_jpeg
#[test]
fn lossy_jpeg_linear_tiles_decode() {
    let (w, h) = (300, 200);
    let samples: Vec<u16> = (0..w * h * 3)
        .map(|i| {
            let (x, y, c) = (i / 3 % w, i / 3 / w, i % 3);
            (40 + (x * 150 / w + y * 50 / h + c * 15) % 200) as u16
        })
        .collect();
    let plane = Plane {
        width: w * 3,
        height: h,
        samples: samples.clone(),
    };
    let table = gamma_table();
    let bytes = linear(
        &plane,
        w,
        8,
        Options {
            codec: Codec::LossyJpeg { quality: 95 },
            tile: Some((256 * 3, 256)),
            raw_tags: vec![
                (50712, Val::Short(table.clone())),
                (50717, Val::Long(vec![65535])),
            ],
            ..Options::default()
        },
    );
    assert!(
        matches!(read(&bytes), Err(PsdError::Unsupported(_))),
        "read_dng refuses a linear image"
    );
    let camera = read_linear(&bytes).expect("lossy reads").camera;
    assert_eq!((camera.width, camera.height), (w, h));
    let total: u64 = camera
        .rgb
        .iter()
        .zip(&samples)
        .map(|(&got, &code)| (got as i64 - table[code as usize] as i64).unsigned_abs())
        .sum();
    let mean = total as f64 / samples.len() as f64;
    assert!(mean < 655.35, "mean absolute difference {mean}");
}

/// A one-IFD 16 × 16 DNG of `chunks` (tiles of `tile` size) and `tags`.
fn custom(chunks: Vec<Vec<u8>>, tile: usize, tags: Vec<(u16, Val)>) -> Vec<u8> {
    let mut all = vec![
        (50706, Val::Byte(vec![1, 4, 0, 0])),
        (254, Val::Long(vec![0])),
        (256, Val::Long(vec![16])),
        (257, Val::Long(vec![16])),
        (258, Val::Short(vec![16])),
        (262, Val::Short(vec![32803])),
        (277, Val::Short(vec![1])),
        (322, Val::Long(vec![tile as u32])),
        (323, Val::Long(vec![tile as u32])),
        (33421, Val::Short(vec![2, 2])),
        (33422, Val::Byte(vec![0, 1, 1, 2])),
    ];
    for (t, v) in tags {
        all.retain(|(o, _)| *o != t);
        all.push((t, v));
    }
    let spec = IfdSpec {
        tags: all,
        chunks: Some((324, 325, chunks)),
        subs: Vec::new(),
    };
    write_tiff(&spec, false, false)
}

// dng_hostile_codecs
#[test]
fn hostile_compressed_chunks_fail_cleanly() {
    let tile: Vec<u8> = (0..16 * 16 * 2).map(|i| (i * 7 % 251) as u8).collect();
    let deflate = |chunk| custom(vec![chunk], 16, vec![(259, Val::Short(vec![8]))]);
    let short_inflate = deflate(zlib(&tile[..tile.len() / 2]));
    let mut cut = zlib(&tile);
    cut.truncate(cut.len() / 2);
    let truncated = deflate(cut);
    let short_packbits = custom(
        vec![packbits(&tile[..tile.len() - 40])],
        16,
        vec![(259, Val::Short(vec![32773]))],
    );
    let mut big_jpeg = Vec::new();
    image::codecs::jpeg::JpegEncoder::new_with_quality(&mut big_jpeg, 90)
        .encode(
            &vec![128u8; 32 * 32 * 3],
            32,
            32,
            image::ExtendedColorType::Rgb8,
        )
        .unwrap();
    let oversize_lossy = custom(
        vec![big_jpeg],
        16,
        vec![
            (258, Val::Short(vec![8; 3])),
            (259, Val::Short(vec![34892])),
            (262, Val::Short(vec![LINEAR_RAW])),
            (277, Val::Short(vec![3])),
        ],
    );
    for (name, bytes) in [
        ("short inflate", &short_inflate),
        ("truncated deflate", &truncated),
        ("short PackBits", &short_packbits),
    ] {
        assert!(read(bytes).is_err(), "{name} must fail");
    }
    assert!(
        matches!(read_linear(&oversize_lossy), Err(PsdError::Invalid(_))),
        "oversize lossy frame must fail"
    );

    let valid = deflate(zlib(&tile));
    read(&valid).expect("the uncut file reads");
    for len in 0..valid.len() {
        assert!(read(&valid[..len]).is_err(), "prefix of {len} bytes");
    }
}

// dng_chunk_rows
#[test]
fn oversized_tiles_fail_on_their_data() {
    // A 2 × 30000 image declaring one 30000² tile behind 20 deflated bytes:
    // whole-chunk decoding would ask for 1.8 GB before finding the data short.
    for (compression, chunk) in [(8u16, zlib(&[0u8; 100])), (32773, packbits(&[0u8; 100]))] {
        let bytes = custom(
            vec![chunk],
            30000,
            vec![
                (256, Val::Long(vec![2])),
                (257, Val::Long(vec![30000])),
                (259, Val::Short(vec![compression])),
            ],
        );
        assert!(
            matches!(read(&bytes), Err(PsdError::Truncated)),
            "compression {compression}: {:?}",
            read(&bytes).err()
        );
    }
}

// dng_jpeg_predictor_ignored
#[test]
fn stray_predictor_on_lossless_jpeg_is_ignored() {
    let plane = noise_plane(16, 12, 65535, 5);
    let opts = |raw_tags| Options {
        codec: Codec::Ljpeg {
            bits: 16,
            predictor: 1,
            components: 2,
            restart: 0,
        },
        raw_tags,
        ..Options::default()
    };
    let plain = read(&dng(&plane, opts(Vec::new()))).expect("plain reads");
    let stray = read(&dng(&plane, opts(vec![(317, Val::Short(vec![2]))])))
        .expect("a stray Predictor is ignored");
    assert_eq!(stray.samples, plain.samples);
}

// dng_lossy_frame_budget
#[test]
fn lossy_frame_is_charged_to_the_budget() {
    // 16 × 8 pixels in one 256² tile: the plane fits, the frame does not.
    let (w, h) = (16, 8);
    let plane = Plane {
        width: w * 3,
        height: h,
        samples: vec![128; w * h * 3],
    };
    let bytes = linear(
        &plane,
        w,
        8,
        Options {
            codec: Codec::LossyJpeg { quality: 90 },
            tile: Some((256 * 3, 256)),
            ..Options::default()
        },
    );
    read_linear(&bytes).expect("reads within the default budget");
    let budget = ImageBudget {
        max_alloc_bytes: 100_000,
        ..ImageBudget::default()
    };
    assert!(
        matches!(read_linear_dng(&bytes, &budget), Err(PsdError::Invalid(m)) if m.contains("budget")),
        "a 196 608-byte frame over a 100 000-byte budget"
    );
}

/// An `OpcodeList2` of `MapPolynomial` opcodes over `area`, one per
/// `(plane, coefficients)`, big-endian as the specification fixes.
fn map_polynomials(area: [u32; 4], maps: &[(u32, &[f64])]) -> Vec<u8> {
    let mut out = (maps.len() as u32).to_be_bytes().to_vec();
    for (plane, c) in maps {
        let mut params: Vec<u8> = area
            .iter()
            .chain(&[*plane, 1, 1, 1, c.len() as u32 - 1])
            .flat_map(|v| v.to_be_bytes())
            .collect();
        c.iter().for_each(|v| params.extend(v.to_be_bytes()));
        for v in [8u32, 0x0103_0000, 0, params.len() as u32] {
            out.extend(v.to_be_bytes());
        }
        out.extend(params);
    }
    out
}

// dng_opcode_maps
#[test]
fn map_polynomials_apply_after_the_levels() {
    // A 4 × 2 linear image: red squared, green unmapped, blue halved and
    // offset; the curve clips at 1.
    let (w, h) = (4, 2);
    let codes: Vec<u16> = (0..w * h * 3).map(|i| (i * 2731 % 65536) as u16).collect();
    let plane = Plane {
        width: w * 3,
        height: h,
        samples: codes.clone(),
    };
    let list = map_polynomials(
        [0, 0, h as u32, w as u32],
        &[(0, &[0.0, 0.0, 1.0]), (2, &[0.6, 0.5])],
    );
    let bytes = linear(
        &plane,
        w,
        16,
        Options {
            codec: Codec::Raw { bits: 16 },
            raw_tags: vec![(51009, Val::Undefined(list))],
            ..Options::default()
        },
    );
    let rgb = read_linear(&bytes).expect("reads").camera.rgb;
    for (i, (&got, &code)) in rgb.iter().zip(&codes).enumerate() {
        let x = code as f64 / 65535.0;
        let y = match i % 3 {
            0 => x * x,
            1 => x,
            _ => (0.6 + 0.5 * x).min(1.0),
        };
        assert_eq!(got, (y * 65535.0).round() as u16, "sample {i}");
    }

    // The CFA reader applies its plane-0 maps to the mosaic.
    let mosaic = noise_plane(16, 12, 65535, 3);
    let list = map_polynomials([0, 0, 12, 16], &[(0, &[0.0, 0.0, 1.0])]);
    let mapped = read(&dng(
        &mosaic,
        Options {
            raw_tags: vec![(51009, Val::Undefined(list))],
            ..Options::default()
        },
    ))
    .expect("mapped reads");
    let plain = uncompressed(&mosaic, 16);
    for (&got, &v) in mapped.samples.iter().zip(&plain) {
        let x = v as f64 / 65535.0;
        assert_eq!(got, (x * x * 65535.0).round() as u16);
    }
}

/// A 3 × 3 inverse by cofactors, independent of the reader's.
fn invert3(m: [[f64; 3]; 3]) -> [[f64; 3]; 3] {
    let c = |r: usize, k: usize| {
        let (r0, r1) = ((r + 1) % 3, (r + 2) % 3);
        let (k0, k1) = ((k + 1) % 3, (k + 2) % 3);
        m[r0][k0] * m[r1][k1] - m[r0][k1] * m[r1][k0]
    };
    let det: f64 = (0..3).map(|k| m[0][k] * c(0, k)).sum();
    std::array::from_fn(|r| std::array::from_fn(|k| c(k, r) / det))
}

/// The sRGB primaries' pairwise sums, a third each: XYZ → cyan, magenta,
/// yellow, green, in thousandths.
const CMYG_MATRIX: [i32; 12] = [
    -303, 560, 367, 1100, -580, 187, 757, 113, -153, -323, 627, 13,
];

// dng_cfa_cmyg
#[test]
fn cmyg_pattern_is_reduced() {
    let plane = noise_plane(16, 12, 65535, 2);
    let neutral = [1.0, 0.9, 0.8, 0.5];
    let bytes = dng(
        &plane,
        Options {
            raw_tags: vec![
                (33422, Val::Byte(vec![0, 1, 3, 2])),
                (50710, Val::Byte(vec![3, 4, 5, 1])),
                (
                    50721,
                    Val::SRational(CMYG_MATRIX.iter().map(|&v| (v, 1000)).collect()),
                ),
                (50778, Val::Short(vec![21])),
                (
                    50728,
                    Val::Rational(neutral.iter().map(|&v| ((v * 10.0) as u32, 10)).collect()),
                ),
            ],
            ..Options::default()
        },
    );
    let image = read(&bytes).expect("CMYG reads");
    assert_eq!(image.cfa.colors, vec![0, 1, 3, 2]);

    let a: Vec<[f64; 3]> = CMYG_MATRIX
        .chunks(3)
        .map(|r| {
            [
                r[0] as f64 / 1000.0,
                r[1] as f64 / 1000.0,
                r[2] as f64 / 1000.0,
            ]
        })
        .collect();
    let ata: [[f64; 3]; 3] =
        std::array::from_fn(|r| std::array::from_fn(|c| a.iter().map(|row| row[r] * row[c]).sum()));
    let inv = invert3(ata);
    let mut p: Vec<[f64; 4]> = (0..3)
        .map(|r| std::array::from_fn(|j| (0..3).map(|k| inv[r][k] * a[j][k]).sum()))
        .collect();
    for row in &mut p {
        let sum: f64 = row.iter().sum();
        assert!(sum > 0.0, "the fixture's rows sum positive");
        row.iter_mut().for_each(|v| *v /= sum);
    }
    let reduction = image.cfa.reduction.as_ref().expect("a reduction");
    assert_eq!(reduction.len(), 4);
    // A clipped sensor (every plane at 1) reaches white in every channel.
    for ch in 0..3 {
        let white: f64 = reduction.iter().map(|column| column[ch]).sum();
        assert!((white - 1.0).abs() < 1e-9, "channel {ch} clips at {white}");
    }
    for (c, column) in reduction.iter().enumerate() {
        for ch in 0..3 {
            assert!(
                (column[ch] - p[ch][c]).abs() < 1e-9,
                "R[{ch}][{c}] {} vs {}",
                column[ch],
                p[ch][c]
            );
        }
    }
    let cm = image.color.color_matrix[0].expect("rewritten ColorMatrix1");
    for r in 0..3 {
        for c in 0..3 {
            let expected: f64 = (0..4).map(|j| p[r][j] * a[j][c]).sum();
            assert!((cm[3 * r + c] - expected).abs() < 1e-9, "CM[{r}][{c}]");
            if r != c {
                assert!(cm[3 * r + c].abs() < 1e-9, "off-diagonal CM[{r}][{c}]");
            }
        }
    }
    let n = image.color.as_shot_neutral.expect("neutral");
    for (ch, got) in n.iter().enumerate() {
        let expected: f64 = (0..4).map(|j| p[ch][j] * neutral[j]).sum();
        assert!((got - expected).abs() < 1e-9, "neutral {ch}");
    }
    assert_eq!(image.color.forward_matrix, [None, None]);
    assert_eq!(image.color.analog_balance, None);
}

// dng_cfa_rgb_order
#[test]
fn permuted_rgb_planes_keep_direct_path() {
    let plane = noise_plane(8, 8, 65535, 3);
    let bytes = dng(
        &plane,
        Options {
            raw_tags: vec![(50710, Val::Byte(vec![2, 1, 0]))],
            ..Options::default()
        },
    );
    let image = read(&bytes).expect("permuted planes read");
    assert_eq!(image.cfa.colors, vec![2, 1, 1, 0]);
    assert!(image.cfa.reduction.is_none());
}

// dng_codec_corpus
#[test]
fn downloaded_codec_samples_decode() {
    let Some(root) = std::env::var_os("PICTURA_RAW_CORPUS") else {
        return;
    };
    let root = std::path::PathBuf::from(root);
    // Spot samples from a separate Python parse (zlib, the float predictor,
    // BlackLevel 2 × 2 and WhiteLevel 15488 over ActiveArea 80, 122).
    type Spot = (usize, usize, u16);
    let floats: [(&str, [Spot; 7]); 2] = [
        (
            "5D3_float32_deflate_x2.dng",
            [
                (0, 0, 1333),
                (1, 0, 1778),
                (0, 1, 1622),
                (1, 1, 645),
                (2898, 1935, 5671),
                (5795, 3869, 1446),
                (1000, 2000, 2403),
            ],
        ),
        (
            "5D3_float32_uncompressed.dng",
            [
                (0, 0, 1331),
                (1, 0, 1770),
                (0, 1, 1624),
                (1, 1, 644),
                (2898, 1935, 5671),
                (5795, 3869, 1443),
                (1000, 2000, 2399),
            ],
        ),
    ];
    for (name, spots) in floats {
        let path = root.join(name);
        let Ok(bytes) = std::fs::read(&path) else {
            eprintln!("skipping {}: not present", path.display());
            continue;
        };
        let image = read(&bytes).unwrap_or_else(|e| panic!("{name}: {e}"));
        assert_eq!((image.width, image.height), (5796, 3870), "{name}");
        assert_eq!(image.cfa.colors, vec![0, 1, 1, 2], "{name}");
        for (x, y, expected) in spots {
            assert_eq!(image.samples[y * 5796 + x], expected, "{name} ({x}, {y})");
        }
    }
    // Pillow's decode of the same tiles through each plane's `MapPolynomial`
    // (`OpcodeList2`), `p(v / 255) · 65535`; LibRaw agrees within one code.
    // JPEG decoders may differ by a code or two before the curve.
    type LossySpot = (usize, usize, usize, u16);
    let lossy: [(&str, (usize, usize), [LossySpot; 5]); 2] = [
        (
            "5D3_lossy_3960.dng",
            (3960, 2640),
            [
                (0, 0, 0, 1664),
                (1, 0, 1, 1505),
                (1980, 1320, 2, 4703),
                (3959, 2639, 0, 4051),
                (1000, 1000, 1, 4871),
            ],
        ),
        (
            "5D3_lossy_5760.dng",
            (5760, 3840),
            [
                (0, 0, 0, 1500),
                (1, 0, 1, 1782),
                (2880, 1920, 2, 2062),
                (5759, 3839, 0, 3738),
                (1000, 1000, 1, 3028),
            ],
        ),
    ];
    for (name, (w, h), spots) in lossy {
        let path = root.join(name);
        let Ok(bytes) = std::fs::read(&path) else {
            eprintln!("skipping {}: not present", path.display());
            continue;
        };
        let camera = read_linear(&bytes)
            .unwrap_or_else(|e| panic!("{name}: {e}"))
            .camera;
        assert_eq!((camera.width, camera.height), (w, h), "{name}");
        for (x, y, c, expected) in spots {
            let got = camera.rgb[(y * w + x) * 3 + c];
            assert!(
                (got as i32 - expected as i32).abs() <= 2 * 257,
                "{name} ({x}, {y}, {c}): {got} vs {expected}"
            );
        }
    }
}
