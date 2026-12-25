//! Rendering a solved warp: the fine mesh's triangles are rasterized in
//! output space, each covered pixel centre mapping by barycentric weights to
//! a source point sampled bilinearly (alpha-weighted, edges clamped). The
//! first triangle in grid order owns a pixel; bands of rows run in parallel,
//! each in that order, so the result does not depend on the thread count.
//! ponytail: bilinear sampling, so a strongly minified view aliases.

use pictura_core::{PixelBuffer, Plane};
use rayon::prelude::*;

use super::{edge, AwaWarp, Lens};

/// Rows per parallel band.
const BAND: usize = 16;

/// The layer a warp resamples: its colour planes and optional alpha, each
/// `width * height` samples (a Grayscale layer passes its plane thrice).
#[derive(Debug, Clone)]
pub struct AwaSource {
    width: usize,
    height: usize,
    color: [Plane<u8>; 3],
    alpha: Option<Plane<u8>>,
}

impl AwaSource {
    pub fn new(width: u32, height: u32, color: [Plane<u8>; 3], alpha: Option<Plane<u8>>) -> Self {
        Self {
            width: width.max(1) as usize,
            height: height.max(1) as usize,
            color,
            alpha,
        }
    }

    /// Copy a three- or four-plane source, polling between chunks in a job.
    pub fn from_buffer(buf: &PixelBuffer) -> Option<Self> {
        if !matches!(buf.channels, 3 | 4) {
            return None;
        }
        let n = buf.pixel_count();
        let job = crate::cancel::current();
        let plane = |c: usize| -> Option<Plane<u8>> {
            let mut out = Vec::with_capacity(n);
            for offset in (0..n).step_by(4096) {
                if (offset > 0
                    && crate::cancel::checkpoint(job.as_ref(), "awa-source", offset as u64))
                    || crate::cancel::cancelled(job.as_ref())
                {
                    return None;
                }
                let end = (offset + 4096).min(n);
                out.resize(end, 0);
                buf.data.read_into(c * n + offset, &mut out[offset..end]);
            }
            Some(out.into())
        };
        let color = [plane(0)?, plane(1)?, plane(2)?];
        let alpha = if buf.channels == 4 {
            Some(plane(3)?)
        } else {
            None
        };
        Some(Self::new(buf.width, buf.height, color, alpha))
    }

    /// Straight colour and alpha (0..255) at source point `p`.
    fn sample(&self, p: [f64; 2]) -> [f64; 4] {
        let (w, h) = (self.width, self.height);
        let u = snap(p[0] - 0.5).clamp(0.0, (w - 1) as f64);
        let v = snap(p[1] - 0.5).clamp(0.0, (h - 1) as f64);
        let (x0, y0) = (u.floor() as usize, v.floor() as usize);
        let (fx, fy) = (u - x0 as f64, v - y0 as f64);
        let (x1, y1) = ((x0 + 1).min(w - 1), (y0 + 1).min(h - 1));
        let taps = [
            (y0 * w + x0, (1.0 - fx) * (1.0 - fy)),
            (y0 * w + x1, fx * (1.0 - fy)),
            (y1 * w + x0, (1.0 - fx) * fy),
            (y1 * w + x1, fx * fy),
        ];
        let mut out = [0.0; 4];
        match &self.alpha {
            Some(alpha) => {
                let mut covered = 0.0;
                for &(i, wt) in &taps {
                    let aw = wt * f64::from(alpha[i]);
                    covered += aw;
                    self.add_color(&mut out, i, aw);
                }
                if covered > 0.0 {
                    for v in &mut out[..3] {
                        *v /= covered;
                    }
                } else {
                    for &(i, wt) in &taps {
                        self.add_color(&mut out, i, wt);
                    }
                }
                out[3] = covered;
            }
            None => {
                for &(i, wt) in &taps {
                    self.add_color(&mut out, i, wt);
                }
                out[3] = 255.0;
            }
        }
        out
    }

    fn add_color(&self, out: &mut [f64; 4], i: usize, weight: f64) {
        for (o, plane) in out.iter_mut().zip(&self.color) {
            *o += weight * f64::from(plane[i]);
        }
    }

    /// The layer unwarped: a `w`×`h` premultiplied RGBA8 view whose pixel
    /// `(i, j)` shows layer point `origin + ((i + ½) / zoom, (j + ½) / zoom)`,
    /// clear off the layer.
    pub fn render(
        &self,
        origin: [f64; 2],
        zoom: f64,
        size: (usize, usize),
        out: &mut [u8],
    ) -> Option<()> {
        if size.0 == 0 {
            return Some(());
        }
        let job = crate::cancel::current();
        let (lw, lh) = (self.width as f64, self.height as f64);
        out.par_chunks_mut(size.0 * 4)
            .take(size.1)
            .enumerate()
            .try_for_each(|(j, row)| {
                if crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                let y = origin[1] + (j as f64 + 0.5) / zoom;
                for (i, px) in row.as_chunks_mut::<4>().0.iter_mut().enumerate() {
                    if i.is_multiple_of(256) && crate::cancel::cancelled(job.as_ref()) {
                        return None;
                    }
                    let x = origin[0] + (i as f64 + 0.5) / zoom;
                    let inside = (0.0..lw).contains(&x) && (0.0..lh).contains(&y);
                    px.copy_from_slice(&if inside {
                        premultiplied(self.sample([x, y]))
                    } else {
                        [0; 4]
                    });
                }
                if let Some(job) = &job {
                    pictura_core::job::profile::checkpoint(
                        job,
                        "awa-workspace-band",
                        (j + 1) as u64,
                    );
                }
                Some(())
            })
    }
}

fn snap(v: f64) -> f64 {
    let r = v.round();
    if (v - r).abs() < 1e-6 {
        r
    } else {
        v
    }
}

fn premultiplied(s: [f64; 4]) -> [u8; 4] {
    let a = s[3] / 255.0;
    let byte = |v: f64| v.round().clamp(0.0, 255.0) as u8;
    [byte(s[0] * a), byte(s[1] * a), byte(s[2] * a), byte(s[3])]
}

/// A fine-mesh triangle in view space with its source corners.
struct Tri {
    o: [[f64; 2]; 3],
    s: [[f64; 2]; 3],
    area: f64,
    lo: [f64; 2],
    hi: [f64; 2],
}

/// The warp's triangles mapped to the view `(q − origin)·zoom`, and for each
/// band of `BAND` rows the triangles that reach it, in grid order.
fn setup(
    warp: &AwaWarp,
    origin: [f64; 2],
    zoom: f64,
    size: (usize, usize),
) -> Option<(Vec<Tri>, Vec<Vec<u32>>)> {
    let job = crate::cancel::current();
    let view = |q: [f64; 2]| [(q[0] - origin[0]) * zoom, (q[1] - origin[1]) * zoom];
    let (w, h) = (size.0 as f64, size.1 as f64);
    let mut tris = Vec::new();
    let count = size.1.div_ceil(BAND);
    let mut bands = Vec::with_capacity(count);
    while bands.len() < count {
        if crate::cancel::cancelled(job.as_ref()) {
            return None;
        }
        bands.resize_with(bands.len().saturating_add(1024).min(count), Vec::new);
    }
    if size.0 == 0 || bands.is_empty() {
        return Some((tris, bands));
    }
    for (i, t) in warp.triangles().enumerate() {
        if (i > 0
            && i.is_multiple_of(256)
            && crate::cancel::checkpoint(job.as_ref(), "awa-setup", i as u64))
            || crate::cancel::cancelled(job.as_ref())
        {
            return None;
        }
        let o = t.map(|k| view(warp.fine_out[k]));
        let area = edge(o[0], o[1], o[2]);
        if area.abs() < 1e-12 {
            continue;
        }
        let lo = [
            o[0][0].min(o[1][0]).min(o[2][0]),
            o[0][1].min(o[1][1]).min(o[2][1]),
        ];
        let hi = [
            o[0][0].max(o[1][0]).max(o[2][0]),
            o[0][1].max(o[1][1]).max(o[2][1]),
        ];
        if hi[0] < 0.0 || hi[1] < 0.0 || lo[0] > w || lo[1] > h {
            continue;
        }
        let top = bands.len() - 1;
        let first = (((lo[1] - 0.5).ceil().max(0.0) as usize) / BAND).min(top);
        let last = (((hi[1] - 0.5).floor().max(0.0) as usize) / BAND).min(top);
        let index = tris.len() as u32;
        tris.push(Tri {
            o,
            s: t.map(|k| warp.fine_point(k)),
            area,
            lo,
            hi,
        });
        for (i, band) in bands.iter_mut().take(last + 1).skip(first).enumerate() {
            if i.is_multiple_of(64) && crate::cancel::cancelled(job.as_ref()) {
                return None;
            }
            band.push(index);
        }
    }
    Some((tris, bands))
}

/// The source point each pixel of rows `y0..y0 + rows` shows, NaN where no
/// triangle covers it or it lands past a fisheye's rim.
fn raster_band(
    lens: &Lens,
    tris: &[Tri],
    list: &[u32],
    y0: usize,
    rows: usize,
    width: usize,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) -> Option<Vec<[f64; 2]>> {
    let len = rows * width;
    let mut out = Vec::with_capacity(len);
    while out.len() < len {
        if crate::cancel::cancelled(job) {
            return None;
        }
        out.resize(out.len().saturating_add(1024).min(len), [f64::NAN; 2]);
    }
    for r in 0..rows {
        if crate::cancel::cancelled(job) {
            return None;
        }
        let py = (y0 + r) as f64 + 0.5;
        let line = &mut out[r * width..(r + 1) * width];
        for t in list.iter().map(|&i| &tris[i as usize]) {
            if crate::cancel::cancelled(job) {
                return None;
            }
            if py < t.lo[1] || py > t.hi[1] {
                continue;
            }
            let from = (t.lo[0] - 0.5).ceil().max(0.0) as usize;
            let to = ((t.hi[0] - 0.5).floor()).min(width as f64 - 1.0);
            if to < 0.0 {
                continue;
            }
            for (i, px) in line.iter_mut().enumerate().take(to as usize + 1).skip(from) {
                if i.is_multiple_of(256) && crate::cancel::cancelled(job) {
                    return None;
                }
                if !px[0].is_nan() {
                    continue;
                }
                let p = [i as f64 + 0.5, py];
                let la = edge(t.o[1], t.o[2], p) / t.area;
                let lb = edge(t.o[2], t.o[0], p) / t.area;
                let lc = 1.0 - la - lb;
                if la < -1e-9 || lb < -1e-9 || lc < -1e-9 {
                    continue;
                }
                let s = [
                    la * t.s[0][0] + lb * t.s[1][0] + lc * t.s[2][0],
                    la * t.s[0][1] + lb * t.s[1][1] + lc * t.s[2][1],
                ];
                if !lens.clipped(s) {
                    *px = s;
                }
            }
        }
    }
    Some(out)
}

impl AwaWarp {
    /// The corrected layer as a `w`×`h` premultiplied RGBA8 view whose pixel
    /// `(i, j)` shows output point `origin + ((i + ½) / zoom, (j + ½) / zoom)`,
    /// clear where nothing lands. A cancelled render returns `None`; its
    /// output buffer must then be discarded.
    pub fn render(
        &self,
        source: &AwaSource,
        origin: [f64; 2],
        zoom: f64,
        size: (usize, usize),
        out: &mut [u8],
    ) -> Option<()> {
        if size.0 == 0 || size.1 == 0 {
            return Some(());
        }
        let job = crate::cancel::current();
        let (tris, bands) = setup(self, origin, zoom, size)?;
        out.par_chunks_mut(size.0 * 4 * BAND)
            .take(bands.len())
            .enumerate()
            .try_for_each(|(b, chunk)| {
                if crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                let rows = chunk.len() / (size.0 * 4);
                let coords = raster_band(
                    &self.lens,
                    &tris,
                    &bands[b],
                    b * BAND,
                    rows,
                    size.0,
                    job.as_ref(),
                )?;
                for (i, (px, s)) in chunk
                    .as_chunks_mut::<4>()
                    .0
                    .iter_mut()
                    .zip(&coords)
                    .enumerate()
                {
                    if i.is_multiple_of(256) && crate::cancel::cancelled(job.as_ref()) {
                        return None;
                    }
                    px.copy_from_slice(&if s[0].is_nan() {
                        [0; 4]
                    } else {
                        premultiplied(source.sample(*s))
                    });
                }
                if let Some(job) = &job {
                    pictura_core::job::profile::checkpoint(
                        job,
                        "awa-workspace-band",
                        (b + 1) as u64,
                    );
                }
                Some(())
            })
    }
}

/// Write the corrected `source` over `buf`'s planes.
pub(super) fn commit(warp: &AwaWarp, source: &AwaSource, buf: &mut PixelBuffer) -> Option<()> {
    let (w, h) = (buf.width as usize, buf.height as usize);
    let planes = buf.channels as usize;
    let job = crate::cancel::current();
    let completed = std::sync::atomic::AtomicU64::new(0);
    let (tris, bands) = setup(warp, [0.0; 2], 1.0, (w, h))?;
    let blank: [u8; 4] = if planes == 4 { [0; 4] } else { [255; 4] };
    let results: Option<Vec<Vec<u8>>> = (0..bands.len())
        .into_par_iter()
        .map(|b| {
            if crate::cancel::row_start(job.as_ref(), &completed, "awa-raster") {
                return None;
            }
            let _completed = crate::cancel::Completed(job.as_ref().map(|_| &completed));
            let rows = BAND.min(h - b * BAND);
            let coords = raster_band(
                &warp.lens,
                &tris,
                &bands[b],
                b * BAND,
                rows,
                w,
                job.as_ref(),
            )?;
            let mut out = Vec::with_capacity(coords.len() * planes);
            while out.len() < coords.len() * planes {
                if crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                out.resize(
                    out.len().saturating_add(4096).min(coords.len() * planes),
                    0u8,
                );
            }
            for (i, (px, s)) in out.chunks_exact_mut(planes).zip(&coords).enumerate() {
                if i.is_multiple_of(256) && crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                if s[0].is_nan() {
                    px.copy_from_slice(&blank[..planes]);
                    continue;
                }
                let v = source.sample(*s);
                for (c, o) in px.iter_mut().enumerate() {
                    *o = v[c].round().clamp(0.0, 255.0) as u8;
                }
            }
            Some(out)
        })
        .collect();
    let results = results?;
    let n = w * h;
    let data = &mut *buf.data;
    let mut written = 0u64;
    for (b, band) in results.iter().enumerate() {
        for (k, px) in band.chunks_exact(planes).enumerate() {
            if (k.is_multiple_of(1024)
                && written > 0
                && crate::cancel::checkpoint(job.as_ref(), "awa-writeback", written))
                || (k.is_multiple_of(1024) && crate::cancel::cancelled(job.as_ref()))
            {
                return None;
            }
            let at = b * BAND * w + k;
            for (c, &v) in px.iter().enumerate() {
                data[c * n + at] = v;
            }
            written += 1;
        }
    }
    Some(())
}
