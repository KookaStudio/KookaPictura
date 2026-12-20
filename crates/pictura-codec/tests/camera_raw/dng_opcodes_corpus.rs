//! Real DNGs with opcodes (`codec/dng-raw-reader`, #1814), opt-in: files
//! downloaded from raw.pixls.us (CC0) under `PICTURA_RAW_CORPUS`. No
//! reference tool applies these opcodes, so each develop is compared with the
//! camera's own embedded preview: with its opcode lists it must come closer
//! than a copy whose list tags are renamed away. The Samsung Galaxy S23's
//! linear DNG, whose `OpcodeList2` holds gain maps, is left out: the linear
//! reader refuses its black-level repeat pattern.

use pictura_codec::{decode_raw_source, develop_raw, ImageBudget};

/// The samples and whether each keeps an `OpcodeList3` for the demosaic.
const SAMPLES: [(&str, bool); 6] = [
    ("Pixel_4a_PXL_20201121_100251397.dng", true),
    ("Pixel_7_Pro_PXL_20221204_063131635.dng", true),
    ("Q2_L1000750.DNG", true),
    ("Q_Typ_116_L1070048.DNG", true),
    ("FC220_DJI_0004.DNG", true),
    ("FC7303_DJI_0109.DNG", true),
];
const OPCODE_LISTS: [u16; 3] = [51008, 51009, 51022];
const GRID_WIDTH: usize = 64;

/// The file with every opcode list tag renamed to an unknown tag, found by
/// walking IFD0, its chain and its SubIFDs.
fn without_opcodes(bytes: &[u8]) -> Vec<u8> {
    let be = &bytes[..2] == b"MM";
    let u16_at = |b: &[u8], at: usize| {
        let v = [b[at], b[at + 1]];
        if be {
            u16::from_be_bytes(v)
        } else {
            u16::from_le_bytes(v)
        }
    };
    let u32_at = |b: &[u8], at: usize| {
        let v = [b[at], b[at + 1], b[at + 2], b[at + 3]];
        if be {
            u32::from_be_bytes(v)
        } else {
            u32::from_le_bytes(v)
        }
    } as usize;
    let mut out = bytes.to_vec();
    let mut queue = vec![u32_at(bytes, 4)];
    let mut seen = Vec::new();
    while let Some(ifd) = queue.pop() {
        if ifd == 0 || ifd + 2 > bytes.len() || seen.contains(&ifd) {
            continue;
        }
        seen.push(ifd);
        let count = u16_at(bytes, ifd) as usize;
        for i in 0..count {
            let entry = ifd + 2 + i * 12;
            let tag = u16_at(bytes, entry);
            if OPCODE_LISTS.contains(&tag) {
                let renamed = if be {
                    [0xFE, out[entry + 1]]
                } else {
                    [out[entry], 0xFE]
                };
                out[entry..entry + 2].copy_from_slice(&renamed);
            }
            if tag == 330 {
                let n = u32_at(bytes, entry + 4);
                let at = if n == 1 {
                    entry + 8
                } else {
                    u32_at(bytes, entry + 8)
                };
                queue.extend((0..n).map(|k| u32_at(bytes, at + k * 4)));
            }
        }
        queue.push(u32_at(bytes, ifd + 2 + count * 12));
    }
    out
}

/// The baseline or progressive JPEG in `bytes` with the fewest pixels of
/// those at least 256 wide (the camera preview), by its frame header.
fn camera_preview(bytes: &[u8]) -> image::GrayImage {
    let mut best: Option<(usize, usize)> = None;
    for start in 0..bytes.len().saturating_sub(4) {
        if bytes[start..start + 3] != [0xFF, 0xD8, 0xFF] {
            continue;
        }
        let mut at = start + 2;
        while at + 9 < bytes.len() && bytes[at] == 0xFF {
            let marker = bytes[at + 1];
            let len = u16::from_be_bytes([bytes[at + 2], bytes[at + 3]]) as usize;
            if matches!(marker, 0xC0..=0xC2) {
                let h = u16::from_be_bytes([bytes[at + 5], bytes[at + 6]]) as usize;
                let w = u16::from_be_bytes([bytes[at + 7], bytes[at + 8]]) as usize;
                if w >= 256 && best.is_none_or(|(_, p)| w * h < p) {
                    best = Some((start, w * h));
                }
                break;
            }
            if marker == 0xC3 || marker == 0xDA || len < 2 {
                break;
            }
            at += 2 + len;
        }
    }
    let (start, _) = best.expect("an embedded camera preview");
    image::load_from_memory_with_format(&bytes[start..], image::ImageFormat::Jpeg)
        .expect("the preview decodes")
        .to_luma8()
}

/// Box-averaged values of `value(x, y)` over a `gw × gh` grid of a
/// `w × h` image.
fn grid(
    w: usize,
    h: usize,
    (gw, gh): (usize, usize),
    value: impl Fn(usize, usize) -> f64,
) -> Vec<f64> {
    let mut out = Vec::with_capacity(gw * gh);
    for gy in 0..gh {
        for gx in 0..gw {
            let (x0, x1) = (gx * w / gw, ((gx + 1) * w / gw).max(gx * w / gw + 1));
            let (y0, y1) = (gy * h / gh, ((gy + 1) * h / gh).max(gy * h / gh + 1));
            let (mut sum, mut n) = (0.0, 0.0);
            for y in (y0..y1).step_by(((y1 - y0) / 8).max(1)) {
                for x in (x0..x1).step_by(((x1 - x0) / 8).max(1)) {
                    sum += value(x, y);
                    n += 1.0;
                }
            }
            out.push(sum / n);
        }
    }
    out
}

/// The developed image's luma on a grid `GRID_WIDTH` wide, or on `size`.
fn developed_grid(bytes: &[u8], size: Option<(usize, usize)>) -> (Vec<f64>, (usize, usize)) {
    let budget = ImageBudget::default();
    let source = decode_raw_source(bytes, &budget).expect("decodes");
    assert!(
        source.skipped_opcodes.is_empty(),
        "{:?}",
        source.skipped_opcodes
    );
    let developed = develop_raw(source.camera, &source.look, source.as_shot).expect("develops");
    let (w, h, rgb) = (developed.width, developed.height, &developed.rgb);
    let size = size.unwrap_or((GRID_WIDTH, (GRID_WIDTH * h / w).max(1)));
    let luma = grid(w, h, size, |x, y| {
        let p = &rgb[(y * w + x) * 3..][..3];
        0.2126 * p[0] as f64 + 0.7152 * p[1] as f64 + 0.0722 * p[2] as f64
    });
    (luma, size)
}

/// Mean absolute difference after mapping `a`'s values onto `b`'s by rank,
/// so a global tone curve does not count.
fn matched_difference(a: &[f64], b: &[f64]) -> f64 {
    let mut order: Vec<usize> = (0..a.len()).collect();
    order.sort_by(|&i, &j| a[i].total_cmp(&a[j]));
    let mut sorted = b.to_vec();
    sorted.sort_by(f64::total_cmp);
    let mut matched = vec![0.0; a.len()];
    for (rank, &i) in order.iter().enumerate() {
        matched[i] = sorted[rank];
    }
    matched
        .iter()
        .zip(b)
        .map(|(m, v)| (m - v).abs())
        .sum::<f64>()
        / a.len() as f64
}

/// The preview turned by quarter turns `q`, as a grid of `size`.
fn preview_grid(preview: &image::GrayImage, q: u32, size: (usize, usize)) -> Vec<f64> {
    let turned = match q {
        1 => image::imageops::rotate90(preview),
        2 => image::imageops::rotate180(preview),
        3 => image::imageops::rotate270(preview),
        _ => preview.clone(),
    };
    let (w, h) = (turned.width() as usize, turned.height() as usize);
    grid(w, h, size, |x, y| {
        turned.get_pixel(x as u32, y as u32)[0] as f64
    })
}

// dng_opcode_corpus
#[test]
fn downloaded_opcode_samples_match_their_previews() {
    let Some(root) = std::env::var_os("PICTURA_RAW_CORPUS") else {
        return;
    };
    let root = std::path::PathBuf::from(root);
    let mut totals = (0.0, 0.0);
    for (name, keeps_list3) in SAMPLES {
        let Ok(bytes) = std::fs::read(root.join(name)) else {
            eprintln!("skipping {name}: absent");
            continue;
        };
        if let Ok(image) = pictura_codec::read_raw(&bytes, &ImageBudget::default()) {
            assert!(image.opcodes.skipped.is_empty(), "{name}");
            assert_eq!(!image.opcodes.list3().is_empty(), keeps_list3, "{name}");
        }
        let (with, size) = developed_grid(&bytes, None);
        let (without, _) = developed_grid(&without_opcodes(&bytes), Some(size));
        // The develop is upright and the preview may not be: keep the turn
        // closest to the develop with opcodes for both comparisons.
        let preview = camera_preview(&bytes);
        let target = (0..4)
            .map(|q| preview_grid(&preview, q, size))
            .min_by(|a, b| matched_difference(&with, a).total_cmp(&matched_difference(&with, b)))
            .unwrap();
        let (a, b) = (
            matched_difference(&with, &target),
            matched_difference(&without, &target),
        );
        eprintln!("{name}: with opcodes {a:.1}, without {b:.1}");
        // A phone's own render can tone away a mild gain map (the Pixel 7
        // Pro's), so one file need only not move away.
        assert!(a <= b + 0.1, "{name}: {a} with opcodes, {b} without");
        totals.0 += a;
        totals.1 += b;
    }
    assert!(totals.0 <= 0.8 * totals.1, "{totals:?}");
}
