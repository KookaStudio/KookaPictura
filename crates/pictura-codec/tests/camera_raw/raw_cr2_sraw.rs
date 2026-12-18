//! Canon CR2 small raws (`codec/vendor-raw-containers`, #1875): synthetic
//! sRAW1/sRAW2 CR2s written by `raw/cr2_builder.rs` with strips from
//! `raw/sraw_encode.rs`, and, opt-in, real camera files scored against their
//! embedded JPEGs.

use pictura_codec::{
    as_shot_transform, decode_raw_source, develop_raw, is_cr2_sraw, read_cr2_sraw, read_raw,
    sniff_raw, ImageBudget, PsdError, RawFormat, RawLook,
};

#[allow(dead_code)]
#[path = "dng/builder.rs"]
mod builder;
#[allow(dead_code)]
#[path = "raw/cr2_builder.rs"]
mod cr2_builder;
#[allow(dead_code)]
#[path = "dng/ljpeg_encode.rs"]
mod ljpeg_encode;
#[allow(dead_code)]
#[path = "raw/preview_phase.rs"]
mod preview_phase;
#[path = "raw/sraw_encode.rs"]
mod sraw_encode;

use builder::{Plane, Val};
use cr2_builder::{cr2, Cr2};

const EOS_7D: u32 = 0x8000_0250;
const EOS_40D: u32 = 0x8000_0190;
const EOS_6D: u32 = 0x8000_0302;

/// sRAW white balance (R, G1, G2, B) at the ColorData word LibRaw reads for
/// a 1337-word (7D) or 692-word (40D) block; as-shot at word 63.
fn color_data(len: usize) -> Vec<u16> {
    let mut data = vec![0u16; len];
    data[0] = 7;
    data[63..67].copy_from_slice(&[2166, 1024, 1024, 1524]);
    data[0x4E..0x52].copy_from_slice(&[2048, 1024, 1024, 1536]);
    data
}

struct Sraw {
    width: usize,
    height: usize,
    luma: (usize, usize),
    units: Vec<u16>,
    model: &'static str,
    model_id: u32,
    color_data: Option<Vec<u16>>,
    slices: Option<[u16; 3]>,
    /// Maker-note sensor size and inclusive active area.
    sensor: Option<(usize, usize, [u16; 4])>,
}

impl Sraw {
    fn new(width: usize, height: usize, luma: (usize, usize), units: Vec<u16>) -> Self {
        Self {
            width,
            height,
            luma,
            units,
            model: "Canon EOS 7D",
            model_id: EOS_7D,
            color_data: Some(color_data(1337)),
            slices: None,
            sensor: None,
        }
    }

    fn bytes(&self) -> Vec<u8> {
        let (pw, ph) = self
            .sensor
            .map_or((self.width, self.height), |s| (s.0, s.1));
        let plane = Plane {
            width: pw,
            height: ph,
            samples: Vec::new(),
        };
        let mut spec = Cr2::new(plane, 15);
        spec.strip = Some(sraw_encode::encode(
            &self.units,
            self.width,
            self.height,
            self.luma,
        ));
        spec.slices = self.slices;
        spec.active = self.sensor.map(|s| s.2);
        spec.color_data = self.color_data.clone();
        spec.ifd0_tags = vec![(271, Val::Ascii("Canon")), (272, Val::Ascii(self.model))];
        spec.note_tags = vec![
            (0x0007, Val::Ascii("Firmware Version 2.0.3")),
            (0x0010, Val::Long(vec![self.model_id])),
        ];
        cr2(&spec)
    }
}

fn budget() -> ImageBudget {
    ImageBudget::default()
}

fn normalized(v: i32) -> u16 {
    ((v as u32 * 65535 + 8191) / 16383).min(65535) as u16
}

/// LibRaw's 5D Mark II/7D/50D/1D Mark IV/60D conversion, chroma already
/// offset, scaled by the test colour data's sRAW white balance.
fn hue_formula(y: i32, cb: i32, cr: i32, hue: i32) -> [u16; 3] {
    let (cb, cr) = ((cb << 2) + hue, (cr << 2) + hue);
    let pix = [
        y + ((50 * cb + 22929 * cr) >> 14),
        y + ((-5640 * cb - 11751 * cr) >> 14),
        y + ((29040 * cb - 101 * cr) >> 14),
    ];
    let mul = [4096, 2048, 3072];
    std::array::from_fn(|c| normalized(((pix[c] * mul[c]) >> 10).clamp(0, 32767)))
}

/// LibRaw's other conversion with unit white balance.
fn plain_formula(y: i32, cb: i32, cr: i32, offset: i32) -> [u16; 3] {
    let y = y - offset;
    [y + cr, y + ((-778 * cb - (cr << 11)) >> 12), y + cb].map(|v| normalized(v.clamp(0, 32767)))
}

fn pixel(rgb: &[u16], width: usize, x: usize, y: usize) -> [u16; 3] {
    let at = (y * width + x) * 3;
    [rgb[at], rgb[at + 1], rgb[at + 2]]
}

// cr2_sraw2
#[test]
fn sraw2_units_follow_the_7d_formula() {
    // 16 × 4, luma 2 × 1, two slices of eight columns (16 samples each).
    let luma = |x: usize, y: usize| (1000 + 37 * x + 101 * y) as u16;
    let (cb, cr) = (10, -20);
    let mut units = Vec::new();
    for (scol, ecol) in [(0, 8), (8, 16)] {
        for y in 0..4 {
            for x in (scol..ecol).step_by(2) {
                units.extend([
                    luma(x, y),
                    luma(x + 1, y),
                    (16384 + cb) as u16,
                    (16384 + cr) as u16,
                ]);
            }
        }
    }
    let mut spec = Sraw::new(16, 4, (2, 1), units);
    spec.slices = Some([1, 16, 16]);
    let bytes = spec.bytes();

    assert_eq!(sniff_raw(&bytes), Some(RawFormat::Cr2));
    assert!(is_cr2_sraw(&bytes));
    assert!(matches!(
        read_raw(&bytes, &budget()),
        Err(PsdError::Unsupported(_))
    ));
    let read = read_cr2_sraw(&bytes, &budget()).expect("sRAW2 reads");
    assert_eq!((read.camera.width, read.camera.height), (16, 4));
    assert_eq!(read.model.as_deref(), Some("Canon EOS 7D"));
    // Worked by hand: Y 1000, Cb 10 → 48, Cr −20 → −72 at hue 8; R −101,
    // G +35, B +85; × 4096, 2048, 3072 >> 10; normalized by 16383.
    assert_eq!(pixel(&read.camera.rgb, 16, 0, 0), [14385, 8280, 13021]);
    for y in 0..4 {
        for x in 0..16 {
            assert_eq!(
                pixel(&read.camera.rgb, 16, x, y),
                hue_formula(luma(x, y) as i32, cb, cr, 8),
                "({x}, {y})"
            );
        }
    }
}

// cr2_sraw1
#[test]
fn sraw1_interpolates_chroma() {
    // 8 × 4, luma 2 × 2: four units per frame row, two rows; chroma differs
    // per unit. The 40D converts with the other formula and Y − 512.
    let luma = |x: usize, y: usize| (3000 + 11 * x + 53 * y) as i32;
    let chroma = |k: usize| (40 * k as i32 - 70, 300 - 25 * k as i32);
    let mut units = Vec::new();
    for y in [0, 2] {
        for x in [0, 2, 4, 6] {
            let (cb, cr) = chroma(y / 2 * 4 + x / 2);
            for (dx, dy) in [(0, 0), (1, 0), (0, 1), (1, 1)] {
                units.push(luma(x + dx, y + dy) as u16);
            }
            units.extend([(16384 + cb) as u16, (16384 + cr) as u16]);
        }
    }
    let mut spec = Sraw::new(8, 4, (2, 2), units);
    spec.model = "Canon EOS 40D";
    spec.model_id = EOS_40D;
    spec.color_data = Some({
        let mut d = color_data(692);
        d[0x4E..0x52].copy_from_slice(&[1024; 4]);
        d
    });
    let read = read_cr2_sraw(&spec.bytes(), &budget()).expect("sRAW1 reads");
    assert_eq!((read.camera.width, read.camera.height), (8, 4));

    // Units set chroma at even rows and columns; odd rows average the rows
    // above and below (the last copies the row above), then odd columns
    // average left and right (the last copies its left).
    let avg = |a: i32, b: i32| (a + b + 1) >> 1;
    let mut cb = [[0i32; 8]; 4];
    let mut cr = [[0i32; 8]; 4];
    for y in [0, 2] {
        for x in [0, 2, 4, 6] {
            (cb[y][x], cr[y][x]) = chroma(y / 2 * 4 + x / 2);
        }
    }
    for x in [0, 2, 4, 6] {
        (cb[1][x], cr[1][x]) = (avg(cb[0][x], cb[2][x]), avg(cr[0][x], cr[2][x]));
        (cb[3][x], cr[3][x]) = (cb[2][x], cr[2][x]);
    }
    for y in 0..4 {
        for x in [1, 3, 5] {
            (cb[y][x], cr[y][x]) = (
                avg(cb[y][x - 1], cb[y][x + 1]),
                avg(cr[y][x - 1], cr[y][x + 1]),
            );
        }
        (cb[y][7], cr[y][7]) = (cb[y][6], cr[y][6]);
    }
    // Worked by hand at (1, 1): Y 3064 − 512; Cb 30, Cr 238 from the four
    // units around it; R 2790, G 2552 − 125, B 2582.
    assert_eq!((cb[1][1], cr[1][1]), (30, 238));
    assert_eq!(
        pixel(&read.camera.rgb, 8, 1, 1),
        [normalized(2790), normalized(2427), normalized(2582)]
    );
    for y in 0..4 {
        for x in 0..8 {
            assert_eq!(
                pixel(&read.camera.rgb, 8, x, y),
                plain_formula(luma(x, y), cb[y][x], cr[y][x], 512),
                "({x}, {y})"
            );
        }
    }
}

/// sRAW2 units for a `width × height` image filled row by row without
/// slices, each pixel's luma its index, chroma zero.
fn indexed_units(width: usize, height: usize) -> Vec<u16> {
    let mut units = Vec::new();
    for y in 0..height {
        for x in (0..width).step_by(2) {
            units.extend([
                (y * width + x) as u16,
                (y * width + x + 1) as u16,
                16384,
                16384,
            ]);
        }
    }
    units
}

// cr2_sraw_geometry
#[test]
fn sraw_geometry_follows_libraw() {
    // A frame taller than wide is read swapped: 8 × 16 becomes 16 × 8, its
    // units filling 16-pixel rows.
    let mut tall = Sraw::new(8, 16, (2, 1), indexed_units(16, 8));
    tall.model_id = EOS_6D;
    tall.color_data = Some({
        let mut d = color_data(1313);
        d[0x7B..0x7F].copy_from_slice(&[1024; 4]);
        d
    });
    let read = read_cr2_sraw(&tall.bytes(), &budget()).expect("tall frame reads");
    assert_eq!((read.camera.width, read.camera.height), (16, 8));
    let green = |i: i32| plain_formula(i, 0, 0, 0)[1];
    assert_eq!(pixel(&read.camera.rgb, 16, 5, 3)[1], green(3 * 16 + 5));

    // A 24 × 8 frame (ratio 1/3) takes the maker note's 16 × 12 sensor and
    // is cropped to its active area, left 2, top 1, right 13, bottom 10.
    let mut wide = Sraw::new(24, 8, (2, 1), indexed_units(16, 12));
    wide.model_id = EOS_6D;
    wide.color_data = tall.color_data.clone();
    wide.sensor = Some((16, 12, [2, 1, 13, 10]));
    let read = read_cr2_sraw(&wide.bytes(), &budget()).expect("sensor-size frame reads");
    assert_eq!((read.camera.width, read.camera.height), (12, 10));
    assert_eq!(pixel(&read.camera.rgb, 12, 0, 0)[1], green(16 + 2));
    assert_eq!(pixel(&read.camera.rgb, 12, 11, 9)[1], green(10 * 16 + 13));
}

// cr2_sraw_refused
#[test]
fn hostile_sraws_fail_cleanly() {
    let units = indexed_units(16, 4);
    let mut none = Sraw::new(16, 4, (2, 1), units.clone());
    none.color_data = None;
    assert!(matches!(
        read_cr2_sraw(&none.bytes(), &budget()),
        Err(PsdError::Unsupported(m)) if m.contains("white balance")
    ));
    let mut unknown_layout = Sraw::new(16, 4, (2, 1), units.clone());
    unknown_layout.color_data = Some(color_data(1000));
    assert!(read_cr2_sraw(&unknown_layout.bytes(), &budget()).is_err());

    let bytes = Sraw::new(16, 4, (2, 1), units).bytes();
    for len in 0..bytes.len() {
        let cut = &bytes[..len];
        let _ = is_cr2_sraw(cut);
        assert!(read_cr2_sraw(cut, &budget()).is_err(), "cut at {len}");
        let _ = decode_raw_source(cut, &budget());
    }
    let small = ImageBudget {
        max_dimension: 8,
        ..ImageBudget::default()
    };
    assert!(matches!(
        read_cr2_sraw(&bytes, &small),
        Err(PsdError::Invalid(m)) if m.contains("budget")
    ));
}

// raw_source_sraw
#[test]
fn sraw_decodes_without_demosaic() {
    let bytes = Sraw::new(16, 4, (2, 1), indexed_units(16, 4)).bytes();
    let read = read_cr2_sraw(&bytes, &budget()).unwrap();
    let source = decode_raw_source(&bytes, &budget()).expect("the 7D has colour");
    assert_eq!(source.camera, read.camera);
    assert_eq!(
        source.as_shot,
        as_shot_transform(&read.color).unwrap().white_balance
    );
    assert!(read.color.as_shot_neutral.is_some());

    let mut other = Sraw::new(16, 4, (2, 1), indexed_units(16, 4));
    other.model = "Canon EOS 1100D";
    assert!(matches!(
        decode_raw_source(&other.bytes(), &budget()),
        Err(PsdError::Unsupported(m)) if m.contains("camera colour")
    ));
}

fn srgb_to_linear(v: f64) -> f64 {
    if v <= 0.04045 {
        v / 12.92
    } else {
        ((v + 0.055) / 1.055).powf(2.4)
    }
}

/// CIELAB a*b* of linear sRGB at luminance 0.18, so tone curves drop out.
fn chroma(rgb: [f64; 3]) -> Option<(f64, f64)> {
    let m = [
        [0.4124, 0.3576, 0.1805],
        [0.2126, 0.7152, 0.0722],
        [0.0193, 0.1192, 0.9505],
    ];
    let xyz: [f64; 3] = std::array::from_fn(|r| (0..3).map(|c| m[r][c] * rgb[c]).sum());
    if xyz[1] <= 0.0 {
        return None;
    }
    let white = [0.95047, 1.0, 1.08883];
    let f = |t: f64| {
        if t > 216.0 / 24389.0 {
            t.cbrt()
        } else {
            (24389.0 / 27.0 * t + 16.0) / 116.0
        }
    };
    let [fx, fy, fz]: [f64; 3] = std::array::from_fn(|i| f(xyz[i] / xyz[1] * 0.18 / white[i]));
    Some((500.0 * (fx - fy), 200.0 * (fy - fz)))
}

/// Median chroma difference between `a` and `b` (linear RGB grids of the
/// same cells), over cells neither too dark nor near clipping in either.
fn median_chroma_error(a: &[[f64; 3]], b: &[[f64; 3]]) -> f64 {
    let usable = |p: &[f64; 3]| p.iter().all(|&v| v > 0.004) && p.iter().all(|&v| v < 0.8);
    let mut errors: Vec<f64> = a
        .iter()
        .zip(b)
        .filter(|(p, q)| usable(p) && usable(q))
        .filter_map(|(p, q)| {
            let ((a1, b1), (a2, b2)) = (chroma(*p)?, chroma(*q)?);
            Some((a1 - a2).hypot(b1 - b2))
        })
        .collect();
    assert!(errors.len() >= 20, "too few usable cells");
    errors.sort_by(f64::total_cmp);
    errors[errors.len() / 2]
}

/// Mean linear RGB of a `cols × rows` grid over an interleaved image.
fn cells(
    w: usize,
    h: usize,
    cols: usize,
    rows: usize,
    at: impl Fn(usize, usize) -> [f64; 3],
) -> Vec<[f64; 3]> {
    let mut out = Vec::with_capacity(cols * rows);
    for r in 0..rows {
        for c in 0..cols {
            let (x0, x1) = (c * w / cols, (c + 1) * w / cols);
            let (y0, y1) = (r * h / rows, (r + 1) * h / rows);
            let mut sum = [0f64; 3];
            let mut n = 0f64;
            for y in (y0..y1).step_by(2) {
                for x in (x0..x1).step_by(2) {
                    let p = at(x, y);
                    (0..3).for_each(|i| sum[i] += p[i]);
                    n += 1.0;
                }
            }
            out.push(sum.map(|s| s / n));
        }
    }
    out
}

/// The develop's median chroma difference from the camera's JPEG, ΔE*ab.
/// It catches a swapped or mis-scaled channel, not matrix quality: on
/// raw.pixls.us samples the bodies with spectral matrices score 1.1–5.0, the
/// EOS 7D (the 600D's proxy) 9.4 and the 5DS R 9.1, whose full-size raws of
/// the same scenes score 7.0 and 12.3.
const CORPUS_CHROMA_BOUND: f64 = 10.0;

// cr2_sraw_corpus
#[test]
fn sraw_corpus_matches_previews() {
    let Some(root) = std::env::var_os("PICTURA_SRAW_CORPUS") else {
        return;
    };
    let mut seen = 0;
    let mut over = Vec::new();
    let mut paths: Vec<_> = std::fs::read_dir(&root)
        .expect("corpus directory")
        .map(|e| e.expect("corpus entry").path())
        .collect();
    paths.sort();
    for path in paths {
        let bytes = std::fs::read(&path).unwrap_or_else(|e| panic!("{}: {e}", path.display()));
        if !is_cr2_sraw(&bytes) {
            continue;
        }
        seen += 1;
        let read =
            read_cr2_sraw(&bytes, &budget()).unwrap_or_else(|e| panic!("{}: {e}", path.display()));
        let first = read.camera.rgb[0];
        assert!(
            read.camera.rgb.iter().any(|&v| v != first),
            "{} is flat",
            path.display()
        );
        let source = match decode_raw_source(&bytes, &budget()) {
            Ok(source) => source,
            Err(e) => {
                eprintln!(
                    "{}: {:?} {}: {e}",
                    path.display(),
                    read.model,
                    read.camera.width
                );
                continue;
            }
        };
        let look = RawLook {
            orientation: 1,
            ..source.look.clone()
        };
        let developed = develop_raw(source.camera, &look, source.as_shot).expect("develops");
        let jpeg = preview_phase::ifd0_strip(&bytes)
            .and_then(|j| image::load_from_memory_with_format(j, image::ImageFormat::Jpeg).ok())
            .map(|i| i.to_rgb8());
        let Some(jpeg) = jpeg else {
            eprintln!("{}: no preview", path.display());
            continue;
        };
        let (dw, dh) = (developed.width, developed.height);
        let (jw, jh) = (jpeg.width() as usize, jpeg.height() as usize);
        let ours = cells(dw, dh, 16, 12, |x, y| {
            let at = (y * dw + x) * 3;
            std::array::from_fn(|i| srgb_to_linear(developed.rgb[at + i] as f64 / 65535.0))
        });
        let theirs = cells(jw, jh, 16, 12, |x, y| {
            let p = jpeg.get_pixel(x as u32, y as u32).0;
            p.map(|v| srgb_to_linear(v as f64 / 255.0))
        });
        let error = median_chroma_error(&ours, &theirs);
        eprintln!(
            "{}: {:?} {dw} × {dh}, median chroma ΔE {error:.2}",
            path.display(),
            read.model
        );
        if error > CORPUS_CHROMA_BOUND {
            over.push(format!("{}: {error:.2}", path.display()));
        }
    }
    assert!(seen > 0, "PICTURA_SRAW_CORPUS holds no sRAW CR2");
    assert!(
        over.is_empty(),
        "median chroma ΔE over the bound: {over:#?}"
    );
}
