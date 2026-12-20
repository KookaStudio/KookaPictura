//! DNG opcode lists 1–3 (`codec/dng-raw-reader`, `codec/raw-demosaic`,
//! #1814) against synthetic DNGs from `tests/camera_raw/dng/builder.rs`. The
//! lists are encoded here, big-endian as the specification fixes, and every
//! expected value comes from the specification's formula in the test.

use pictura_codec::{
    decode_raw_source, demosaic, read_dng, read_linear_dng, DemosaicMethod, DngCrop, DngImage,
    ImageBudget, LinearDng, PsdError,
};

#[allow(dead_code)]
#[path = "dng/builder.rs"]
mod builder;
#[allow(dead_code)]
#[path = "dng/ljpeg_encode.rs"]
mod ljpeg_encode;

use builder::{dng, Options, Plane, Val};

const LIST_1: u16 = 51008;
const LIST_2: u16 = 51009;
const LIST_3: u16 = 51022;
const LINEAR_RAW: u16 = 34892;

fn read(bytes: &[u8]) -> Result<DngImage, PsdError> {
    read_dng(bytes, &ImageBudget::default())
}

fn read_linear(bytes: &[u8]) -> Result<LinearDng, PsdError> {
    read_linear_dng(bytes, &ImageBudget::default())
}

fn words(values: &[u32]) -> Vec<u8> {
    values.iter().flat_map(|v| v.to_be_bytes()).collect()
}

fn doubles(values: &[f64]) -> Vec<u8> {
    values.iter().flat_map(|v| v.to_be_bytes()).collect()
}

fn floats(values: &[f32]) -> Vec<u8> {
    values.iter().flat_map(|v| v.to_be_bytes()).collect()
}

/// An opcode list of `(id, flags, parameters)`.
fn opcode_list(ops: &[(u32, u32, Vec<u8>)]) -> Vec<u8> {
    let mut out = (ops.len() as u32).to_be_bytes().to_vec();
    for (id, flags, params) in ops {
        out.extend(words(&[*id, 0x0104_0000, *flags, params.len() as u32]));
        out.extend(params);
    }
    out
}

fn tag(list: u16, ops: &[(u32, u32, Vec<u8>)]) -> (u16, Val) {
    (list, Val::Undefined(opcode_list(ops)))
}

/// An area opcode's header: `[top, left, bottom, right]`, planes, pitches.
fn area(rect: [u32; 4], plane: u32, planes: u32, pitch: [u32; 2]) -> Vec<u8> {
    let mut v = rect.to_vec();
    v.extend([plane, planes, pitch[0], pitch[1]]);
    words(&v)
}

/// A per-row (`id` 10, 12) or per-column (11, 13) opcode.
fn line(
    id: u32,
    rect: [u32; 4],
    plane: u32,
    pitch: [u32; 2],
    values: &[f32],
) -> (u32, u32, Vec<u8>) {
    let mut p = area(rect, plane, 1, pitch);
    p.extend(words(&[values.len() as u32]));
    p.extend(floats(values));
    (id, 0, p)
}

fn polynomial(rect: [u32; 4], plane: u32, c: &[f64]) -> (u32, u32, Vec<u8>) {
    let mut p = area(rect, plane, 1, [1, 1]);
    p.extend(words(&[c.len() as u32 - 1]));
    p.extend(doubles(c));
    (8, 0, p)
}

/// A linear DNG of `width × height` pixels from interleaved RGB `samples`.
fn linear(width: usize, height: usize, samples: Vec<u16>, mut opts: Options) -> Vec<u8> {
    let mut tags = vec![
        (256, Val::Long(vec![width as u32])),
        (258, Val::Short(vec![16; 3])),
        (262, Val::Short(vec![LINEAR_RAW])),
        (277, Val::Short(vec![3])),
    ];
    tags.append(&mut opts.raw_tags);
    opts.raw_tags = tags;
    let plane = Plane {
        width: width * 3,
        height,
        samples,
    };
    dng(&plane, opts)
}

fn with_tags(raw_tags: Vec<(u16, Val)>) -> Options {
    Options {
        raw_tags,
        ..Options::default()
    }
}

fn mosaic(width: usize, height: usize, sample: impl Fn(usize, usize) -> u16) -> Plane {
    Plane {
        width,
        height,
        samples: (0..width * height)
            .map(|i| sample(i % width, i / width))
            .collect(),
    }
}

fn unit(v: u16) -> f64 {
    v as f64 / 65535.0
}

fn code(u: f64) -> u16 {
    (u.clamp(0.0, 1.0) * 65535.0).round() as u16
}

fn close(got: u16, want: u16, what: &str) {
    assert!(got.abs_diff(want) <= 1, "{what}: {got} vs {want}");
}

/// The test's own bilinear sample of plane `p` of `rgb` at a continuous
/// position (pixel centres at `x + ½`), clamped to the image.
fn bilinear(rgb: &[u16], (w, h): (usize, usize), x: f64, y: f64, p: usize) -> f64 {
    let fx = (x - 0.5).clamp(0.0, (w - 1) as f64);
    let fy = (y - 0.5).clamp(0.0, (h - 1) as f64);
    let (x0, y0) = (fx.floor() as usize, fy.floor() as usize);
    let (x1, y1) = ((x0 + 1).min(w - 1), (y0 + 1).min(h - 1));
    let (tx, ty) = (fx - x0 as f64, fy - y0 as f64);
    let at = |x: usize, y: usize| unit(rgb[(y * w + x) * 3 + p]);
    let top = at(x0, y0) * (1.0 - tx) + at(x1, y0) * tx;
    let bottom = at(x0, y1) * (1.0 - tx) + at(x1, y1) * tx;
    top * (1.0 - ty) + bottom * ty
}

// dng_opcode_list1
#[test]
fn list1_runs_on_stored_values() {
    let plane = mosaic(16, 12, |_, _| 20000);
    let scale = line(12, [0, 0, 12, 16], 0, [1, 1], &[2.0; 12]);
    let image = read(&dng(
        &plane,
        with_tags(vec![
            (50714, Val::Long(vec![1000])),
            (50717, Val::Long(vec![61000])),
            tag(LIST_1, &[scale]),
        ]),
    ))
    .expect("reads");
    let want = ((40000.0 - 1000.0) / 60000.0 * 65535.0_f64).round() as u16;
    assert!(
        image.samples.iter().all(|&v| v == want),
        "scaled before the levels"
    );
}

// dng_opcode_list3_mosaic
#[test]
fn list3_runs_after_the_demosaic() {
    let plane = mosaic(16, 12, |_, _| 30000);
    let halve = line(13, [0, 0, 12, 16], 2, [1, 1], &[0.5; 16]);
    let with = read(&dng(&plane, with_tags(vec![tag(LIST_3, &[halve])]))).expect("reads");
    let without = read(&dng(&plane, Options::default())).expect("reads");
    assert_eq!(
        with.samples, without.samples,
        "list 3 waits for the demosaic"
    );
    assert!(!with.opcodes.list3().is_empty());
    let budget = ImageBudget::default();
    let a = demosaic(&with, DemosaicMethod::Bilinear, &budget)
        .unwrap()
        .rgb;
    let b = demosaic(&without, DemosaicMethod::Bilinear, &budget)
        .unwrap()
        .rgb;
    for (got, plain) in a.as_chunks::<3>().0.iter().zip(b.as_chunks::<3>().0) {
        assert_eq!(got[..2], plain[..2]);
        assert_eq!(got[2], (plain[2] as f64 * 0.5).round() as u16);
    }
}

// dng_opcode_list3_linear
#[test]
fn linear_dng_applies_list3() {
    let codes: Vec<u16> = (0..4 * 2 * 3).map(|i| (i * 2731 % 65536) as u16).collect();
    let bytes = linear(
        4,
        2,
        codes.clone(),
        with_tags(vec![
            tag(LIST_2, &[polynomial([0, 0, 2, 4], 0, &[0.0, 0.0, 1.0])]),
            tag(LIST_3, &[line(12, [0, 0, 2, 4], 0, [1, 1], &[0.5, 0.5])]),
        ]),
    );
    let read = read_linear(&bytes).expect("reads");
    assert!(read.opcodes.list3().is_empty(), "applied, not kept");
    for (i, (&got, &v)) in read.camera.rgb.iter().zip(&codes).enumerate() {
        let x = unit(v);
        let want = if i % 3 == 0 { code(x * x * 0.5) } else { v };
        close(got, want, &format!("sample {i}"));
    }
}

// dng_opcode_delta_scale
#[test]
fn deltas_and_scales_per_row_and_column() {
    let half = 32768u16;
    let ops = [
        line(10, [0, 0, 4, 4], 0, [2, 1], &[0.1, -0.1]),
        line(13, [0, 0, 4, 4], 1, [1, 1], &[2.0, 1.0, 1.0, 0.5]),
    ];
    let rgb = read_linear(&linear(
        4,
        4,
        vec![half; 48],
        with_tags(vec![tag(LIST_2, &ops)]),
    ))
    .expect("reads")
    .camera
    .rgb;
    for (i, px) in rgb.as_chunks::<3>().0.iter().enumerate() {
        let (x, y) = (i % 4, i / 4);
        // Row pitch 2 reaches rows 0 and 2 only.
        let delta = [0.1f32 as f64, 0.0, -0.1f32 as f64, 0.0][y];
        assert_eq!(px[0], code(unit(half) + delta), "red at {x}, {y}");
        let scale = [2.0, 1.0, 1.0, 0.5][x];
        assert_eq!(px[1], code(unit(half) * scale), "green at {x}, {y}");
        assert_eq!(px[2], half, "blue untouched");
    }
    assert_eq!(rgb[1], 65535, "clipped");

    let wrong = line(11, [0, 0, 4, 4], 0, [1, 1], &[0.1; 3]);
    let bytes = linear(4, 4, vec![half; 48], with_tags(vec![tag(LIST_2, &[wrong])]));
    assert!(matches!(read_linear(&bytes), Err(PsdError::Invalid(_))));
}

// dng_opcode_gain_map
#[test]
fn gain_map_lifts_the_corners() {
    let quarter = 16384u16;
    let mut p = area([0, 0, 8, 8], 0, 3, [1, 1]);
    p.extend(words(&[2, 2]));
    p.extend(doubles(&[1.0, 1.0, 0.0, 0.0]));
    p.extend(words(&[1]));
    p.extend(floats(&[1.0, 2.0, 2.0, 4.0]));
    let rgb = read_linear(&linear(
        8,
        8,
        vec![quarter; 8 * 8 * 3],
        with_tags(vec![tag(LIST_2, &[(9, 0, p)])]),
    ))
    .expect("reads")
    .camera
    .rgb;
    for (i, px) in rgb.as_chunks::<3>().0.iter().enumerate() {
        let (v, h) = (((i / 8) as f64 + 0.5) / 8.0, ((i % 8) as f64 + 0.5) / 8.0);
        let top = 1.0 * (1.0 - h) + 2.0 * h;
        let bottom = 2.0 * (1.0 - h) + 4.0 * h;
        let g = top * (1.0 - v) + bottom * v;
        for &s in px {
            close(s, code(unit(quarter) * g), &format!("pixel {i}"));
        }
    }
}

// dng_opcode_bad_constant
#[test]
fn dead_pixels_by_constant_are_fixed() {
    let ramp = |x: usize, y: usize| (1000 + 100 * x + 50 * y) as u16;
    let dead = [(4, 4), (5, 4), (5, 5)];
    let plane = mosaic(16, 12, |x, y| {
        if dead.contains(&(x, y)) {
            0
        } else {
            ramp(x, y)
        }
    });
    let fix = (4, 0, words(&[0, 0]));
    let fixed = read(&dng(&plane, with_tags(vec![tag(LIST_1, &[fix])]))).expect("reads");
    for y in 0..12 {
        for x in 0..16 {
            let got = fixed.samples[y * 16 + x];
            // A linear ramp's same-colour neighbours average to its own value.
            close(got, ramp(x, y), &format!("{x}, {y}"));
            if !dead.contains(&(x, y)) {
                assert_eq!(got, ramp(x, y), "{x}, {y} untouched");
            }
        }
    }
}

// dng_opcode_bad_list
#[test]
fn listed_bad_pixels_are_fixed() {
    // BGGR: blue at even/even, red at odd/odd.
    let flat = |x: usize, y: usize| match (x % 2, y % 2) {
        (0, 0) => 10000u16,
        (1, 1) => 30000,
        _ => 20000,
    };
    let bad = |x: usize, y: usize| (x, y) == (9, 7) || ((2..5).contains(&x) && (2..5).contains(&y));
    let plane = mosaic(16, 12, |x, y| if bad(x, y) { 65535 } else { flat(x, y) });
    let fix = (5, 0, words(&[3, 1, 1, 7, 9, 2, 2, 5, 5]));
    let image = read(&dng(
        &plane,
        with_tags(vec![
            (33422, Val::Byte(vec![2, 1, 1, 0])),
            tag(LIST_2, &[fix]),
        ]),
    ))
    .expect("reads");
    for y in 0..12 {
        for x in 0..16 {
            assert_eq!(image.samples[y * 16 + x], flat(x, y), "{x}, {y}");
        }
    }
}

// dng_opcode_vignette
#[test]
fn radial_vignette_scales_by_radius() {
    let quarter = 16384u16;
    let vignette = (3, 0, doubles(&[1.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.5]));
    let rgb = read_linear(&linear(
        9,
        9,
        vec![quarter; 9 * 9 * 3],
        with_tags(vec![tag(LIST_3, &[vignette])]),
    ))
    .expect("reads")
    .camera
    .rgb;
    let m = (4.5f64 * 4.5 * 2.0).sqrt();
    for (i, px) in rgb.as_chunks::<3>().0.iter().enumerate() {
        let (dx, dy) = ((i % 9) as f64 + 0.5 - 4.5, (i / 9) as f64 + 0.5 - 4.5);
        let r2 = (dx * dx + dy * dy) / (m * m);
        for &s in px {
            close(s, code(unit(quarter) * (1.0 + r2)), &format!("pixel {i}"));
        }
    }
    assert_eq!(rgb[(4 * 9 + 4) * 3], quarter, "the centre");
}

fn ramp_rgb(w: usize, h: usize) -> Vec<u16> {
    (0..w * h * 3)
        .map(|i| {
            let (px, p) = (i / 3, i % 3);
            (1000 + 2000 * (px % w) + 1500 * (px / w) + 300 * p) as u16
        })
        .collect()
}

/// `WarpRectilinear` (`fisheye` false) or `WarpFisheye` with one plane of
/// radial terms `kr` and the centre in the middle.
fn warp(fisheye: bool, kr: [f64; 4]) -> (u32, u32, Vec<u8>) {
    let mut p = words(&[1]);
    p.extend(doubles(&kr));
    if !fisheye {
        p.extend(doubles(&[0.0, 0.0]));
    }
    p.extend(doubles(&[0.5, 0.5]));
    (if fisheye { 2 } else { 1 }, 0, p)
}

/// Checks a warped 16 × 16 ramp against the test's own sampling of the
/// source at `source(d)`, a normalized offset from the centre.
fn check_warp(op: (u32, u32, Vec<u8>), source: impl Fn(f64, f64) -> (f64, f64)) {
    let (w, h) = (16, 16);
    let src = ramp_rgb(w, h);
    let rgb = read_linear(&linear(
        w,
        h,
        src.clone(),
        with_tags(vec![tag(LIST_3, &[op])]),
    ))
    .expect("reads")
    .camera
    .rgb;
    let (c, m) = (8.0, (2.0f64 * 64.0).sqrt());
    for y in 0..h {
        for x in 0..w {
            let (dx, dy) = ((x as f64 + 0.5 - c) / m, (y as f64 + 0.5 - c) / m);
            let (sx, sy) = source(dx, dy);
            for p in 0..3 {
                let want = code(bilinear(&src, (w, h), c + m * sx, c + m * sy, p));
                close(rgb[(y * w + x) * 3 + p], want, &format!("{x}, {y}, {p}"));
            }
        }
    }
}

// dng_opcode_warp_rectilinear
#[test]
fn rectilinear_warps_resample() {
    let (w, h) = (16, 16);
    let identity = read_linear(&linear(
        w,
        h,
        ramp_rgb(w, h),
        with_tags(vec![tag(LIST_3, &[warp(false, [1.0, 0.0, 0.0, 0.0])])]),
    ))
    .expect("reads");
    for (i, (&got, &v)) in identity.camera.rgb.iter().zip(&ramp_rgb(w, h)).enumerate() {
        close(got, v, &format!("identity sample {i}"));
    }
    check_warp(warp(false, [0.5, 0.0, 0.0, 0.0]), |dx, dy| {
        (0.5 * dx, 0.5 * dy)
    });
}

// dng_opcode_warp_fisheye
#[test]
fn fisheye_warp_resamples() {
    check_warp(warp(true, [1.0, 0.0, 0.0, 0.0]), |dx, dy| {
        let r = dx.hypot(dy);
        if r == 0.0 {
            (0.0, 0.0)
        } else {
            (r.atan() / r * dx, r.atan() / r * dy)
        }
    });
}

// dng_opcode_warp_planes
#[test]
fn warp_planes_and_budget_are_checked() {
    let mut two = words(&[2]);
    two.extend(doubles(&[1.0, 0.0, 0.0, 0.0, 0.0, 0.0].repeat(2)));
    two.extend(doubles(&[0.5, 0.5]));
    let bytes = linear(
        4,
        4,
        vec![1000; 48],
        with_tags(vec![tag(LIST_3, &[(1, 0, two)])]),
    );
    assert!(matches!(read_linear(&bytes), Err(PsdError::Invalid(_))));

    let budget = ImageBudget {
        max_document_bytes: 60_000,
        ..ImageBudget::default()
    };
    let samples = vec![1000; 64 * 64 * 3];
    let warped = linear(
        64,
        64,
        samples.clone(),
        with_tags(vec![tag(LIST_3, &[warp(false, [1.0, 0.0, 0.0, 0.0])])]),
    );
    assert!(matches!(
        read_linear_dng(&warped, &budget),
        Err(PsdError::Invalid(_))
    ));
    let plain = linear(64, 64, samples, Options::default());
    read_linear_dng(&plain, &budget).expect("fits without the warp");
}

// dng_opcode_trim
#[test]
fn trims_narrow_the_default_crop() {
    let plane = mosaic(20, 16, |x, y| (x * 1000 + y * 100) as u16);
    let active = (50829, Val::Long(vec![2, 2, 14, 18]));
    let trimmed = read(&dng(
        &plane,
        with_tags(vec![
            active.clone(),
            tag(LIST_1, &[(6, 0, words(&[4, 4, 16, 20]))]),
            tag(LIST_3, &[(6, 0, words(&[0, 0, 10, 12]))]),
        ]),
    ))
    .expect("reads");
    let plain = read(&dng(&plane, with_tags(vec![active]))).expect("reads");
    assert_eq!(
        trimmed.default_crop,
        DngCrop {
            x: 2.0,
            y: 2.0,
            width: 10.0,
            height: 8.0,
        }
    );
    assert_eq!(trimmed.samples, plain.samples);
    assert_eq!((trimmed.width, trimmed.height), (16, 12));
    assert!(trimmed.opcodes.list3_trimmed(), "list 3 starts in the trim");
    assert!(!plain.opcodes.list3_trimmed());
}

fn identity_colour() -> Vec<(u16, Val)> {
    let one = (10000, 10000);
    let zero = (0, 10000);
    vec![
        (
            50721,
            Val::SRational(vec![one, zero, zero, zero, one, zero, zero, zero, one]),
        ),
        (50778, Val::Short(vec![21])),
        (50728, Val::Rational(vec![(1, 1), (1, 1), (1, 1)])),
    ]
}

// dng_opcode_skipped
#[test]
fn unknown_opcodes_are_reported() {
    let plane = mosaic(16, 12, |x, y| (x * 3000 + y * 500) as u16);
    let mut tags = identity_colour();
    tags.push(tag(
        LIST_2,
        &[(14, 0, vec![1, 2]), (99, 1, vec![3]), (14, 0, vec![])],
    ));
    tags.push(tag(LIST_3, &[(40, 0, vec![0; 8])]));
    let bytes = dng(&plane, with_tags(tags));
    let want = vec!["WarpRectilinear2".to_string(), "opcode 40".to_string()];
    assert_eq!(read(&bytes).expect("reads").opcodes.skipped, want);
    let source = decode_raw_source(&bytes, &ImageBudget::default()).expect("develops");
    assert_eq!(source.skipped_opcodes, want);
}

// demosaic_opcode_budget
#[test]
fn list3_warp_is_charged_to_the_budget() {
    let plane = mosaic(64, 64, |x, y| (x * 500 + y * 300) as u16);
    let warped = read(&dng(
        &plane,
        with_tags(vec![tag(LIST_3, &[warp(false, [1.0, 0.0, 0.0, 0.0])])]),
    ))
    .expect("reads");
    let plain = read(&dng(&plane, Options::default())).expect("reads");
    // Output 24 576 bytes, input 8 192: fits once, not with the warp's copy.
    let budget = ImageBudget {
        max_document_bytes: 40_000,
        ..ImageBudget::default()
    };
    assert!(matches!(
        demosaic(&warped, DemosaicMethod::Ahd, &budget),
        Err(PsdError::Invalid(_))
    ));
    demosaic(&plain, DemosaicMethod::Ahd, &budget).expect("fits without the warp");
}
