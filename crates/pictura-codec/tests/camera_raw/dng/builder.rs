//! A minimal TIFF/BigTIFF writer that lays out synthetic DNGs for the reader
//! tests: image chunks first, then each IFD after its value blobs.

use super::ljpeg_encode;

#[derive(Clone)]
pub enum Val {
    Byte(Vec<u8>),
    Ascii(&'static str),
    Short(Vec<u16>),
    Long(Vec<u32>),
    Rational(Vec<(u32, u32)>),
    SRational(Vec<(i32, i32)>),
    Float(Vec<f32>),
    /// Type 7 bytes; only the CR2 builder writes colour data this way.
    #[allow(dead_code)]
    Undefined(Vec<u8>),
    /// An entry whose value already sits at `at`, written as an offset only.
    /// Only the CR2 builder points at a maker note this way.
    #[allow(dead_code)]
    At {
        typ: u16,
        count: u32,
        at: u32,
    },
}

impl Val {
    fn encode(&self, be: bool) -> (u16, u64, Vec<u8>) {
        let mut out = Vec::new();
        let (typ, count) = match self {
            Val::Byte(v) => {
                out.extend(v);
                (1, v.len())
            }
            Val::Ascii(s) => {
                out.extend(s.bytes());
                out.push(0);
                (2, s.len() + 1)
            }
            Val::Short(v) => {
                v.iter().for_each(|&x| out.extend(u16b(x, be)));
                (3, v.len())
            }
            Val::Long(v) => {
                v.iter().for_each(|&x| out.extend(u32b(x, be)));
                (4, v.len())
            }
            Val::Rational(v) => {
                v.iter().for_each(|&(n, d)| {
                    out.extend(u32b(n, be));
                    out.extend(u32b(d, be));
                });
                (5, v.len())
            }
            Val::SRational(v) => {
                v.iter().for_each(|&(n, d)| {
                    out.extend(u32b(n as u32, be));
                    out.extend(u32b(d as u32, be));
                });
                (10, v.len())
            }
            Val::Undefined(v) => {
                out.extend(v);
                (7, v.len())
            }
            Val::Float(v) => {
                for &x in v {
                    out.extend(if be { x.to_be_bytes() } else { x.to_le_bytes() });
                }
                (11, v.len())
            }
            Val::At { .. } => unreachable!("written by write_ifd"),
        };
        (typ, count as u64, out)
    }
}

fn u16b(v: u16, be: bool) -> [u8; 2] {
    if be {
        v.to_be_bytes()
    } else {
        v.to_le_bytes()
    }
}

fn u32b(v: u32, be: bool) -> [u8; 4] {
    if be {
        v.to_be_bytes()
    } else {
        v.to_le_bytes()
    }
}

fn u64b(v: u64, be: bool) -> [u8; 8] {
    if be {
        v.to_be_bytes()
    } else {
        v.to_le_bytes()
    }
}

#[derive(Default)]
pub struct IfdSpec {
    pub tags: Vec<(u16, Val)>,
    /// `(offsets tag, byte counts tag, chunks)`.
    pub chunks: Option<(u16, u16, Vec<Vec<u8>>)>,
    pub subs: Vec<IfdSpec>,
}

fn set(tags: &mut Vec<(u16, Val)>, tag: u16, val: Val) {
    tags.retain(|(t, _)| *t != tag);
    tags.push((tag, val));
}

fn align(out: &mut Vec<u8>) {
    if out.len() % 2 == 1 {
        out.push(0);
    }
}

pub fn write_ifd(out: &mut Vec<u8>, spec: &IfdSpec, be: bool, big: bool) -> u64 {
    let subs: Vec<u32> = spec
        .subs
        .iter()
        .map(|s| write_ifd(out, s, be, big) as u32)
        .collect();
    let mut tags = Vec::new();
    if let Some((off_tag, cnt_tag, chunks)) = &spec.chunks {
        let mut offsets = Vec::new();
        for c in chunks {
            align(out);
            offsets.push(out.len() as u32);
            out.extend(c);
        }
        tags.push((*off_tag, Val::Long(offsets)));
        tags.push((
            *cnt_tag,
            Val::Long(chunks.iter().map(|c| c.len() as u32).collect()),
        ));
    }
    if !subs.is_empty() {
        tags.push((330, Val::Long(subs)));
    }
    for (t, v) in &spec.tags {
        set(&mut tags, *t, v.clone());
    }
    tags.sort_by_key(|(t, _)| *t);
    let inline = if big { 8 } else { 4 };
    let mut entries = Vec::new();
    for (tag, val) in &tags {
        if let Val::At { typ, count, at } = *val {
            let value = if big {
                u64b(at as u64, be).to_vec()
            } else {
                u32b(at, be).to_vec()
            };
            entries.push((*tag, typ, count as u64, value));
            continue;
        }
        let (typ, count, data) = val.encode(be);
        let value = if data.len() > inline {
            align(out);
            let at = out.len() as u64;
            out.extend(&data);
            if big {
                u64b(at, be).to_vec()
            } else {
                u32b(at as u32, be).to_vec()
            }
        } else {
            let mut v = data;
            v.resize(inline, 0);
            v
        };
        entries.push((*tag, typ, count, value));
    }
    align(out);
    let at = out.len() as u64;
    if big {
        out.extend(u64b(entries.len() as u64, be));
    } else {
        out.extend(u16b(entries.len() as u16, be));
    }
    for (tag, typ, count, value) in entries {
        out.extend(u16b(tag, be));
        out.extend(u16b(typ, be));
        if big {
            out.extend(u64b(count, be));
        } else {
            out.extend(u32b(count as u32, be));
        }
        out.extend(value);
    }
    out.extend(vec![0; inline]);
    at
}

pub fn write_tiff(ifd0: &IfdSpec, be: bool, big: bool) -> Vec<u8> {
    let mut out = if be { b"MM".to_vec() } else { b"II".to_vec() };
    if big {
        out.extend(u16b(43, be));
        out.extend(u16b(8, be));
        out.extend(u16b(0, be));
        out.extend([0; 8]);
    } else {
        out.extend(u16b(42, be));
        out.extend([0; 4]);
    }
    let first = write_ifd(&mut out, ifd0, be, big);
    if big {
        out[8..16].copy_from_slice(&u64b(first, be));
    } else {
        out[4..8].copy_from_slice(&u32b(first as u32, be));
    }
    out
}

pub struct Plane {
    pub width: usize,
    pub height: usize,
    pub samples: Vec<u16>,
}

/// A deterministic plane of values in `0..=max` (fixed LCG seed).
pub fn noise_plane(width: usize, height: usize, max: u16, seed: u64) -> Plane {
    let mut state = seed;
    let samples = (0..width * height)
        .map(|i| {
            state = state
                .wrapping_mul(6364136223846793005)
                .wrapping_add(1442695040888963407);
            // A smooth ramp plus noise, so predictions see real neighbours.
            let ramp = (i % width) as u64 * max as u64 / width as u64;
            ((ramp + (state >> 33) % (max as u64 / 4 + 1)) % (max as u64 + 1)) as u16
        })
        .collect();
    Plane {
        width,
        height,
        samples,
    }
}

#[derive(Clone, Copy)]
pub enum Codec {
    Raw {
        bits: u16,
    },
    Ljpeg {
        bits: u8,
        predictor: u8,
        components: usize,
        restart: usize,
    },
    /// Compression 8; `predictor` 1, 2, 34892 or 34893 differencing samples
    /// `stride` apart (8 or 16 bits when it is not 1).
    Deflate {
        bits: u16,
        predictor: u16,
        stride: usize,
    },
    /// Compression 32773, packed bits as `Raw`.
    PackBits {
        bits: u16,
    },
    /// `SampleFormat` 3 words of `bits` (16, 24, 32), uncompressed or
    /// deflated; `predictor` 1, 3, 34894 or 34895 with byte stride `stride`.
    /// Plane samples are indices into `Options::floats`.
    Float {
        bits: u16,
        predictor: u16,
        stride: usize,
        deflate: bool,
    },
    /// Compression 34892: 8-bit samples, three to a pixel, as baseline JPEG.
    LossyJpeg {
        quality: u8,
    },
}

pub struct Options {
    pub codec: Codec,
    pub tile: Option<(usize, usize)>,
    pub rows_per_strip: Option<usize>,
    pub big_endian: bool,
    pub bigtiff: bool,
    pub in_subifd: bool,
    pub dng_version: bool,
    /// Applied last, so they override the generated tags.
    pub raw_tags: Vec<(u16, Val)>,
    pub ifd0_tags: Vec<(u16, Val)>,
    /// Extra zero rows encoded into every lossless JPEG frame.
    pub ljpeg_pad_rows: usize,
    /// The values `Codec::Float` samples index.
    pub floats: Vec<f32>,
}

impl Default for Options {
    fn default() -> Self {
        Self {
            codec: Codec::Raw { bits: 16 },
            tile: None,
            rows_per_strip: None,
            big_endian: false,
            bigtiff: false,
            in_subifd: false,
            dng_version: true,
            raw_tags: Vec::new(),
            ifd0_tags: Vec::new(),
            ljpeg_pad_rows: 0,
            floats: Vec::new(),
        }
    }
}

fn pack(samples: &[u16], width: usize, rows: usize, bits: u16, be: bool) -> Vec<u8> {
    let mut out = Vec::new();
    for r in 0..rows {
        let row = &samples[r * width..][..width];
        match bits {
            8 => out.extend(row.iter().map(|&v| v as u8)),
            16 => row.iter().for_each(|&v| out.extend(u16b(v, be))),
            _ => {
                let mut acc = 0u64;
                let mut n = 0;
                for &v in row {
                    acc = (acc << bits) | v as u64;
                    n += bits;
                    while n >= 8 {
                        n -= 8;
                        out.push((acc >> n) as u8);
                    }
                }
                if n > 0 {
                    out.push((acc << (8 - n)) as u8);
                }
            }
        }
    }
    out
}

pub fn zlib(bytes: &[u8]) -> Vec<u8> {
    use std::io::Write;
    let mut e = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::best());
    e.write_all(bytes).unwrap();
    e.finish().unwrap()
}

/// TIFF PackBits: repeat packets for runs of three or more, literals else.
pub fn packbits(bytes: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    let mut i = 0;
    while i < bytes.len() {
        let run = bytes[i..]
            .iter()
            .take(128)
            .take_while(|&&b| b == bytes[i])
            .count();
        if run >= 3 {
            out.push((1 - run as i32) as u8);
            out.push(bytes[i]);
            i += run;
            continue;
        }
        let start = i;
        while i < bytes.len() && i - start < 128 {
            let ahead = bytes[i..]
                .iter()
                .take(3)
                .take_while(|&&b| b == bytes[i])
                .count();
            if ahead >= 3 {
                break;
            }
            i += 1;
        }
        out.push((i - start - 1) as u8);
        out.extend(&bytes[start..i]);
    }
    out
}

/// `v` as a big-endian word of a float with `exp_bits` biased by `bias` and
/// `man_bits` of mantissa, rounded half away from zero; `v` is finite.
pub fn float_bits(v: f32, exp_bits: u32, man_bits: u32, bias: i32) -> u32 {
    let sign = if v.is_sign_negative() { 1u32 } else { 0 };
    let a = (v as f64).abs();
    if a == 0.0 {
        return sign << (exp_bits + man_bits);
    }
    let mut e = a.log2().floor() as i32;
    let (exp, man) = if e < 1 - bias {
        (
            0,
            (a / 2f64.powi(1 - bias - man_bits as i32)).round() as u32,
        )
    } else {
        let mut m = ((a / 2f64.powi(e) - 1.0) * (1u64 << man_bits) as f64).round() as u32;
        if m == 1 << man_bits {
            e += 1;
            m = 0;
        }
        ((e + bias) as u32, m)
    };
    (sign << (exp_bits + man_bits)) | (exp << man_bits) | man
}

/// The value of a word `float_bits` produced.
pub fn float_value(word: u32, exp_bits: u32, man_bits: u32, bias: i32) -> f32 {
    let sign = if word >> (exp_bits + man_bits) & 1 == 1 {
        -1.0
    } else {
        1.0
    };
    let exp = (word >> man_bits) & ((1 << exp_bits) - 1);
    let frac = (word & ((1 << man_bits) - 1)) as f64 / (1u64 << man_bits) as f64;
    let v = if exp == 0 {
        frac * 2f64.powi(1 - bias)
    } else {
        (1.0 + frac) * 2f64.powi(exp as i32 - bias)
    };
    (sign * v) as f32
}

/// A float as the big-endian word bytes of a `bits`-wide format.
pub fn float_word(v: f32, bits: u16) -> Vec<u8> {
    match bits {
        16 => (float_bits(v, 5, 10, 15) as u16).to_be_bytes().to_vec(),
        24 => float_bits(v, 7, 16, 63).to_be_bytes()[1..].to_vec(),
        _ => v.to_be_bytes().to_vec(),
    }
}

/// What a `bits`-wide float word decodes to.
pub fn float_rounded(v: f32, bits: u16) -> f32 {
    match bits {
        16 => float_value(float_bits(v, 5, 10, 15), 5, 10, 15),
        24 => float_value(float_bits(v, 7, 16, 63), 7, 16, 63),
        _ => v,
    }
}

fn difference(samples: &[u16], width: usize, rows: usize, stride: usize) -> Vec<u16> {
    let mut out = samples[..width * rows].to_vec();
    for r in 0..rows {
        let row = &mut out[r * width..][..width];
        for i in (stride..width).rev() {
            row[i] = row[i].wrapping_sub(row[i - stride]);
        }
    }
    out
}

fn encode_chunk(samples: &[u16], tw: usize, rows: usize, opts: &Options) -> Vec<u8> {
    match opts.codec {
        Codec::Raw { bits } => pack(samples, tw, rows, bits, opts.big_endian),
        Codec::Ljpeg {
            bits,
            predictor,
            components,
            restart,
        } => {
            let mut s = samples.to_vec();
            s.resize((rows + opts.ljpeg_pad_rows) * tw, 0);
            ljpeg_encode::encode(
                &s,
                tw / components,
                rows + opts.ljpeg_pad_rows,
                components,
                bits,
                predictor,
                restart,
            )
        }
        Codec::Deflate {
            bits,
            predictor,
            stride,
        } => {
            let samples = if predictor == 1 {
                samples[..tw * rows].to_vec()
            } else {
                difference(samples, tw, rows, stride)
            };
            zlib(&pack(&samples, tw, rows, bits, opts.big_endian))
        }
        Codec::PackBits { bits } => packbits(&pack(samples, tw, rows, bits, opts.big_endian)),
        Codec::Float {
            bits,
            predictor,
            stride,
            deflate,
        } => {
            let wb = bits as usize / 8;
            let mut out = Vec::new();
            for r in 0..rows {
                let words: Vec<Vec<u8>> = samples[r * tw..][..tw]
                    .iter()
                    .map(|&i| float_word(opts.floats[i as usize], bits))
                    .collect();
                if predictor == 1 {
                    for w in words {
                        if opts.big_endian {
                            out.extend(w);
                        } else {
                            out.extend(w.into_iter().rev());
                        }
                    }
                    continue;
                }
                let mut row = vec![0u8; tw * wb];
                for (i, w) in words.iter().enumerate() {
                    (0..wb).for_each(|k| row[k * tw + i] = w[k]);
                }
                for i in (stride..row.len()).rev() {
                    row[i] = row[i].wrapping_sub(row[i - stride]);
                }
                out.extend(row);
            }
            if deflate {
                zlib(&out)
            } else {
                out
            }
        }
        Codec::LossyJpeg { quality } => {
            let rgb: Vec<u8> = samples[..tw * rows].iter().map(|&v| v as u8).collect();
            let mut out = Vec::new();
            image::codecs::jpeg::JpegEncoder::new_with_quality(&mut out, quality)
                .encode(
                    &rgb,
                    (tw / 3) as u32,
                    rows as u32,
                    image::ExtendedColorType::Rgb8,
                )
                .unwrap();
            out
        }
    }
}

pub fn dng(plane: &Plane, opts: Options) -> Vec<u8> {
    let (w, h) = (plane.width, plane.height);
    let (bits, compression, predictor, float) = match opts.codec {
        Codec::Raw { bits } => (bits, 1, 1, false),
        Codec::Ljpeg { bits, .. } => (bits as u16, 7, 1, false),
        Codec::Deflate {
            bits, predictor, ..
        } => (bits, 8, predictor, false),
        Codec::PackBits { bits } => (bits, 32773, 1, false),
        Codec::Float {
            bits,
            predictor,
            deflate,
            ..
        } => (bits, if deflate { 8 } else { 1 }, predictor, true),
        Codec::LossyJpeg { .. } => (8, 34892, 1, false),
    };
    let chunks = match opts.tile {
        Some((tw, th)) => {
            let mut chunks = Vec::new();
            for ty in (0..h).step_by(th) {
                for tx in (0..w).step_by(tw) {
                    let mut tile = vec![0u16; tw * th];
                    for r in 0..th.min(h - ty) {
                        for c in 0..tw.min(w - tx) {
                            tile[r * tw + c] = plane.samples[(ty + r) * w + tx + c];
                        }
                    }
                    chunks.push(encode_chunk(&tile, tw, th, &opts));
                }
            }
            (324, 325, chunks)
        }
        None => {
            let rps = opts.rows_per_strip.unwrap_or(h);
            let chunks = (0..h)
                .step_by(rps)
                .map(|y| {
                    let rows = rps.min(h - y);
                    encode_chunk(&plane.samples[y * w..(y + rows) * w], w, rows, &opts)
                })
                .collect();
            (273, 279, chunks)
        }
    };
    let mut raw_tags = vec![
        (254, Val::Long(vec![0])),
        (256, Val::Long(vec![w as u32])),
        (257, Val::Long(vec![h as u32])),
        (258, Val::Short(vec![bits])),
        (259, Val::Short(vec![compression])),
        (262, Val::Short(vec![32803])),
        (277, Val::Short(vec![1])),
        (33421, Val::Short(vec![2, 2])),
        (33422, Val::Byte(vec![0, 1, 1, 2])),
    ];
    if predictor != 1 {
        raw_tags.push((317, Val::Short(vec![predictor])));
    }
    if float {
        raw_tags.push((339, Val::Short(vec![3])));
    }
    match opts.tile {
        Some((tw, th)) => {
            raw_tags.push((322, Val::Long(vec![tw as u32])));
            raw_tags.push((323, Val::Long(vec![th as u32])));
        }
        None => raw_tags.push((
            278,
            Val::Long(vec![opts.rows_per_strip.unwrap_or(h) as u32]),
        )),
    }
    let raw = IfdSpec {
        tags: raw_tags,
        chunks: Some(chunks),
        subs: Vec::new(),
    };
    let mut ifd0_tags = Vec::new();
    if opts.dng_version {
        ifd0_tags.push((50706, Val::Byte(vec![1, 4, 0, 0])));
    }
    let mut ifd0 = if opts.in_subifd {
        ifd0_tags.extend([
            (254, Val::Long(vec![1])),
            (256, Val::Long(vec![8])),
            (257, Val::Long(vec![8])),
            (262, Val::Short(vec![2])),
        ]);
        IfdSpec {
            tags: ifd0_tags,
            chunks: None,
            subs: vec![raw],
        }
    } else {
        let mut raw = raw;
        raw.tags.extend(ifd0_tags);
        raw
    };
    for (t, v) in opts.raw_tags {
        if ifd0.subs.is_empty() {
            set(&mut ifd0.tags, t, v);
        } else {
            set(&mut ifd0.subs[0].tags, t, v);
        }
    }
    for (t, v) in opts.ifd0_tags {
        set(&mut ifd0.tags, t, v);
    }
    write_tiff(&ifd0, opts.big_endian, opts.bigtiff)
}
