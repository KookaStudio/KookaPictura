//! Liquify's commit: a Catmull-Rom mesh and Catmull-Rom source, rows the
//! mesh leaves alone copied untouched.

use pictura_core::PixelBuffer;
use rayon::prelude::*;

use super::{catmull_rom, LiquifyMesh};
use crate::{validate, FilterError};

/// Resample every plane of `buf` through `mesh` (stretched to fit when the
/// sizes differ): each pixel shows the source at `p + d(p)`, edge pixels
/// repeating past the layer. An alpha plane moves with the colour, as in the
/// dialog's preview; the planes resample straight, not premultiplied as the
/// preview does, so a semi-transparent edge's colour can differ from it.
/// ponytail: straight resampling; a premultiplied commit would close that gap.
pub fn liquify(buf: &mut PixelBuffer, mesh: &LiquifyMesh) -> Result<(), FilterError> {
    validate(buf)?;
    let job = crate::cancel::current();
    let mut identity = true;
    for (i, chunk) in mesh.d.blocks().enumerate() {
        if crate::cancel::cancelled(job.as_ref()) {
            return Err(FilterError::Cancelled);
        }
        if i > 0 && crate::cancel::checkpoint(job.as_ref(), "liquify-mesh", i as u64) {
            return Err(FilterError::Cancelled);
        }
        identity &= chunk.iter().all(|v| v[0] == 0.0 && v[1] == 0.0);
        if !identity {
            break;
        }
    }
    if identity {
        return Ok(());
    }
    let scaled;
    let mesh = if mesh.width != buf.width || mesh.height != buf.height {
        scaled = mesh
            .scaled_to_cancellable(buf.width, buf.height)
            .ok_or(FilterError::Cancelled)?;
        &scaled
    } else {
        mesh
    };
    if crate::cancel::cancelled(job.as_ref()) {
        return Err(FilterError::Cancelled);
    }
    let (w, h) = (buf.width as usize, buf.height as usize);
    let n = w * h;
    let planes = buf.channels as usize;
    let src = crate::cancel::clone_bytes(&buf.data[..planes * n], job.as_ref())
        .ok_or(FilterError::Cancelled)?;
    let mut moved = Vec::with_capacity(mesh.rows);
    for row in 0..mesh.rows {
        let start = row * mesh.cols;
        let mut touched = false;
        for offset in (0..mesh.cols).step_by(1024) {
            if crate::cancel::cancelled(job.as_ref()) {
                return Err(FilterError::Cancelled);
            }
            let end = (offset + 1024).min(mesh.cols);
            if (start + offset..start + end).any(|i| {
                let v = mesh.d[i];
                v[0] != 0.0 || v[1] != 0.0
            }) {
                touched = true;
                break;
            }
        }
        moved.push(touched);
    }
    // Outside the processing rectangle every sample is the source, so only
    // the rows and columns inside it are resampled.
    let (x0, x1, y0, y1) = match mesh.clip {
        Some(c) => (
            c.left.max(0) as usize,
            c.right.min(w as i32).max(0) as usize,
            c.top.max(0) as usize,
            c.bottom.min(h as i32).max(0) as usize,
        ),
        None => (0, w, 0, h),
    };
    let completed = std::sync::atomic::AtomicU64::new(0);
    type ResampledRows = Vec<Option<(usize, Vec<u8>)>>;
    let rows: Option<ResampledRows> = (y0..y1)
        .into_par_iter()
        .map(|y| {
            if crate::cancel::row_start(job.as_ref(), &completed, "liquify-row") {
                return None;
            }
            let gy = y as f64 / mesh.cell;
            let iy = gy.floor() as isize;
            let touched =
                (iy - 1..=iy + 2).any(|j| j >= 0 && (j as usize) < mesh.rows && moved[j as usize]);
            if !touched {
                return Some(None);
            }
            let _completed = crate::cancel::Completed(job.as_ref().map(|_| &completed));
            let mut out = Vec::with_capacity(planes * w);
            while out.len() < planes * w {
                if crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                out.resize(out.len().saturating_add(4096).min(planes * w), 0u8);
            }
            for c in 0..planes {
                for (dst, src) in out[c * w..(c + 1) * w]
                    .chunks_mut(4096)
                    .zip(src[c * n + y * w..c * n + (y + 1) * w].chunks(4096))
                {
                    if crate::cancel::cancelled(job.as_ref()) {
                        return None;
                    }
                    dst.copy_from_slice(src);
                }
            }
            for x in x0..x1 {
                if x.is_multiple_of(32) && crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                let d = mesh.sample_cubic(x as f64 / mesh.cell, gy);
                let u = snap(x as f64 + d[0]);
                let v = snap(y as f64 + d[1]);
                let (ix, iy) = (u.floor(), v.floor());
                let (wx, wy) = (catmull_rom(u - ix), catmull_rom(v - iy));
                let (ix, iy) = (ix as i64, iy as i64);
                for c in 0..planes {
                    let plane = &src[c * n..(c + 1) * n];
                    let mut acc = 0.0f64;
                    for (jj, wyj) in wy.iter().enumerate() {
                        let sy = (iy - 1 + jj as i64).clamp(0, h as i64 - 1) as usize;
                        let row = &plane[sy * w..(sy + 1) * w];
                        for (ii, wxi) in wx.iter().enumerate() {
                            let sx = (ix - 1 + ii as i64).clamp(0, w as i64 - 1) as usize;
                            acc += f64::from(row[sx]) * wxi * wyj;
                        }
                    }
                    out[c * w + x] = acc.round().clamp(0.0, 255.0) as u8;
                }
            }
            Some(Some((y, out)))
        })
        .collect();
    let rows = rows.ok_or(FilterError::Cancelled)?;
    let data = &mut *buf.data;
    let mut written = 0u64;
    for (y, row) in rows.into_iter().flatten() {
        for c in 0..planes {
            for (dst, src) in data[c * n + y * w..c * n + (y + 1) * w]
                .chunks_mut(4096)
                .zip(row[c * w..(c + 1) * w].chunks(4096))
            {
                if (written > 0
                    && crate::cancel::checkpoint(job.as_ref(), "liquify-writeback", written))
                    || crate::cancel::cancelled(job.as_ref())
                {
                    return Err(FilterError::Cancelled);
                }
                dst.copy_from_slice(src);
                written += 1;
            }
        }
    }
    Ok(())
}

/// Rounds coordinates within float noise of a pixel so an unmoved pixel reads
/// its source exactly.
fn snap(t: f64) -> f64 {
    if (t - t.round()).abs() < 1e-7 {
        t.round()
    } else {
        t
    }
}
