//! Scores a CR2's 2 × 2 phase against the camera's own rendering: the
//! full-size preview JPEG in IFD0's strip (#1476).

const LAYOUTS: [[u8; 4]; 4] = [[0, 1, 1, 2], [2, 1, 1, 0], [1, 0, 2, 1], [1, 2, 0, 1]];
const CELLS: usize = 120;

/// IFD0's strip of a little-endian CR2.
pub fn ifd0_strip(bytes: &[u8]) -> Option<&[u8]> {
    let u16_at = |at: usize| Some(u16::from_le_bytes(bytes.get(at..at + 2)?.try_into().ok()?));
    let u32_at = |at: usize| Some(u32::from_le_bytes(bytes.get(at..at + 4)?.try_into().ok()?));
    let ifd = u32_at(4)? as usize;
    let (mut start, mut len) = (None, None);
    for e in 0..u16_at(ifd)? as usize {
        let at = ifd + 2 + 12 * e;
        let value = match u16_at(at + 2)? {
            3 => u32::from(u16_at(at + 8)?),
            _ => u32_at(at + 8)?,
        } as usize;
        match u16_at(at)? {
            0x111 => start = Some(value),
            0x117 => len = Some(value),
            _ => {}
        }
    }
    let start = start?;
    bytes.get(start..start.checked_add(len?)?)
}

/// The 2 × 2 layout whose rendering matches the preview best: for each
/// candidate, the Pearson correlation of log(R/G) and log(B/G) between the
/// plane's quarter planes and the gamma-2.2 linearized preview, both
/// box-averaged onto a grid `CELLS` wide, averaged over the two. `None` when
/// the preview does not decode or is transposed against the plane.
pub fn best_phase(samples: &[u16], width: usize, height: usize, jpeg: &[u8]) -> Option<[u8; 4]> {
    let preview = image::load_from_memory_with_format(jpeg, image::ImageFormat::Jpeg)
        .ok()?
        .to_rgb8();
    let (pw, ph) = (preview.width() as usize, preview.height() as usize);
    if (pw > ph) != (width > height) {
        return None;
    }
    let (qw, qh) = (width / 2, height / 2);
    let rows = (CELLS * qh).div_ceil(qw).max(1);
    let quarters: Vec<Vec<f64>> = (0..4)
        .map(|p| {
            grid(qw, qh, rows, |x, y| {
                f64::from(samples[(2 * y + p / 2) * width + 2 * x + p % 2]) / 65535.0
            })
        })
        .collect();
    let lin: Vec<f64> = preview
        .as_raw()
        .iter()
        .map(|&v| (f64::from(v) / 255.0).powf(2.2))
        .collect();
    let channel = |c: usize| grid(pw, ph, rows, |x, y| lin[(y * pw + x) * 3 + c]);
    let (pr, pg, pb) = (channel(0), channel(1), channel(2));
    let reference = (log_ratio(&pr, &pg), log_ratio(&pb, &pg));
    let score = |layout: &[u8; 4]| {
        let at = |c| layout.iter().position(|&v| v == c).unwrap();
        let g2 = layout.iter().rposition(|&v| v == 1).unwrap();
        let g: Vec<f64> = quarters[at(1)]
            .iter()
            .zip(&quarters[g2])
            .map(|(a, b)| (a + b) / 2.0)
            .collect();
        let cr = log_ratio(&quarters[at(0)], &g);
        let cb = log_ratio(&quarters[at(2)], &g);
        (pearson(&cr, &reference.0) + pearson(&cb, &reference.1)) / 2.0
    };
    LAYOUTS
        .into_iter()
        .max_by(|a, b| score(a).total_cmp(&score(b)))
}

/// Box means of a `w × h` source on a grid `CELLS` wide and `rows` tall.
fn grid(w: usize, h: usize, rows: usize, at: impl Fn(usize, usize) -> f64) -> Vec<f64> {
    let mut out = Vec::with_capacity(CELLS * rows);
    for cy in 0..rows {
        let (y0, y1) = (cy * h / rows, ((cy + 1) * h / rows).max(cy * h / rows + 1));
        for cx in 0..CELLS {
            let (x0, x1) = (
                cx * w / CELLS,
                ((cx + 1) * w / CELLS).max(cx * w / CELLS + 1),
            );
            let mut sum = 0.0;
            for y in y0..y1.min(h) {
                for x in x0..x1.min(w) {
                    sum += at(x, y);
                }
            }
            out.push(sum / ((y1.min(h) - y0) * (x1.min(w) - x0)).max(1) as f64);
        }
    }
    out
}

fn log_ratio(a: &[f64], b: &[f64]) -> Vec<f64> {
    const EPS: f64 = 1e-4;
    a.iter()
        .zip(b)
        .map(|(a, b)| (a + EPS).ln() - (b + EPS).ln())
        .collect()
}

fn pearson(a: &[f64], b: &[f64]) -> f64 {
    let n = a.len() as f64;
    let (ma, mb) = (a.iter().sum::<f64>() / n, b.iter().sum::<f64>() / n);
    let (mut ab, mut aa, mut bb) = (0.0, 0.0, 0.0);
    for (x, y) in a.iter().zip(b) {
        ab += (x - ma) * (y - mb);
        aa += (x - ma) * (x - ma);
        bb += (y - mb) * (y - mb);
    }
    ab / (aa * bb).sqrt().max(f64::MIN_POSITIVE)
}
