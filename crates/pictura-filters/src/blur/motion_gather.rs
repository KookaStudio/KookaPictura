use pictura_core::PixelBuffer;
use rayon::prelude::*;

pub(super) fn gather(
    buf: &mut PixelBuffer,
    stage: &'static str,
    sample: impl Fn(usize, &[u8]) -> ([u8; 4], u8) + Sync,
) -> Option<Vec<u8>> {
    let n = buf.pixel_count();
    let planes = (buf.channels as usize).min(4);
    let job = crate::cancel::current();
    let job = job.as_ref();
    let src = &buf.data[..planes * n];
    let mut gathered = Vec::with_capacity(n);
    while gathered.len() < n {
        if crate::cancel::cancelled(job)
            || (!gathered.is_empty()
                && crate::cancel::checkpoint(job, "motion-allocate", gathered.len() as u64))
        {
            return None;
        }
        gathered.resize((gathered.len() + 1024).min(n), ([0; 4], 0));
    }
    let completed = std::sync::atomic::AtomicU64::new(0);
    gathered
        .par_chunks_mut(32)
        .enumerate()
        .try_for_each(|(block, pixels)| {
            if crate::cancel::row_start(job, &completed, stage) {
                return Err(());
            }
            for (offset, out) in pixels.iter_mut().enumerate() {
                if crate::cancel::cancelled(job) {
                    return Err(());
                }
                *out = sample(block * 32 + offset, src);
            }
            if job.is_some() {
                completed.fetch_add(pixels.len() as u64, std::sync::atomic::Ordering::Relaxed);
            }
            Ok(())
        })
        .ok()?;
    let mut weights = Vec::with_capacity(n);
    for (block, pixels) in gathered.chunks(1024).enumerate() {
        if crate::cancel::cancelled(job)
            || (block > 0 && crate::cancel::checkpoint(job, "motion-writeback", block as u64))
        {
            return None;
        }
        let start = block * 1024;
        for c in 0..planes {
            let at = c * n + start;
            for (dst, (pixel, _)) in buf.data[at..at + pixels.len()].iter_mut().zip(pixels) {
                *dst = pixel[c];
            }
        }
        weights.extend(pixels.iter().map(|(_, weight)| *weight));
    }
    (!crate::cancel::cancelled(job)).then_some(weights)
}
