//! Cooperative checkpoints for PSD reads performed inside a filter job.

use pictura_core::job::{self, JobProgress};
use std::io::Read;
use std::sync::Arc;

use crate::error::PsdError;

pub(crate) fn check() -> Result<(), PsdError> {
    if job::current().is_some_and(|job| job.cancelled()) {
        Err(PsdError::Cancelled)
    } else {
        Ok(())
    }
}

pub(super) fn within<T>(job: Option<&Arc<JobProgress>>, f: impl FnOnce() -> T) -> T {
    match job {
        Some(job) => pictura_core::job::scope(job, f),
        None => f(),
    }
}

pub(crate) fn copy(bytes: &[u8]) -> Result<Vec<u8>, PsdError> {
    if job::current().is_none() {
        return Ok(bytes.to_vec());
    }
    let mut out = Vec::new();
    reserve(&mut out, bytes.len())?;
    for bytes in bytes.chunks(32 * 1024) {
        check()?;
        out.extend_from_slice(bytes);
    }
    Ok(out)
}

pub(crate) fn zeroed<T: Default + Clone>(len: usize) -> Result<Vec<T>, PsdError> {
    if job::current().is_none() {
        return Ok(vec![T::default(); len]);
    }
    let mut out = Vec::new();
    reserve(&mut out, len)?;
    while out.len() < len {
        check()?;
        out.resize((out.len() + 4096).min(len), T::default());
    }
    Ok(out)
}

pub(crate) fn reserve<T>(vec: &mut Vec<T>, len: usize) -> Result<(), PsdError> {
    vec.try_reserve_exact(len)
        .map_err(|error| PsdError::Invalid(error.to_string()))
}

pub(super) struct ZipInput<'a>(pub(super) &'a [u8]);

impl Read for ZipInput<'_> {
    fn read(&mut self, output: &mut [u8]) -> std::io::Result<usize> {
        if let Some(job) = job::current() {
            if job.cancelled() {
                return Err(std::io::Error::other("PSD decoding was cancelled"));
            }
            let len = output.len().min(32 * 1024);
            self.0.read(&mut output[..len])
        } else {
            self.0.read(output)
        }
    }
}

pub(crate) fn copy_plane_range<T: pictura_core::TileSample>(
    source: &pictura_core::Plane<T>,
    start: usize,
    len: usize,
) -> Result<Vec<T>, PsdError> {
    if job::current().is_none() {
        return Ok(source[start..start + len].to_vec());
    }
    let mut out = Vec::new();
    reserve(&mut out, len)?;
    for index in (0..len).step_by(4096) {
        check()?;
        let count = (len - index).min(4096);
        out.resize(index + count, T::default());
        source.read_into(start + index, &mut out[index..]);
    }
    Ok(out)
}

pub(crate) fn append_plane(
    out: &mut Vec<u8>,
    plane: &pictura_core::Plane<u8>,
) -> Result<(), PsdError> {
    if job::current().is_none() {
        out.extend_from_slice(plane);
        return Ok(());
    }
    for start in (0..plane.len()).step_by(32 * 1024) {
        check()?;
        let cursor = out.len();
        let count = (plane.len() - start).min(32 * 1024);
        out.resize(cursor + count, 0);
        plane.read_into(start, &mut out[cursor..]);
    }
    Ok(())
}

pub(super) fn inflate(mut stream: impl Read, out: &mut Vec<u8>) -> Result<(), PsdError> {
    if job::current().is_none() {
        stream.read_to_end(out).map_err(|_| bad_zip())?;
        return Ok(());
    }
    let mut scratch = [0; 32 * 1024];
    loop {
        check()?;
        match stream.read(&mut scratch) {
            Ok(0) => return Ok(()),
            Ok(count) => {
                out.extend_from_slice(&scratch[..count]);
                #[cfg(test)]
                ZIP_CHUNK_HOOK.with(|hook| {
                    if let Some(hook) = hook.get() {
                        hook(out.len());
                    }
                });
            }
            Err(error) if error.kind() == std::io::ErrorKind::Interrupted => continue,
            Err(_) => {
                check()?;
                return Err(bad_zip());
            }
        }
    }
}

pub(super) fn samples_from_bytes(
    bytes: &[u8],
    depth: pictura_core::BitDepth,
) -> Result<pictura_core::Samples, PsdError> {
    use pictura_core::{BitDepth, Samples};

    if job::current().is_none() {
        return Ok(Samples::from_bytes(bytes, depth));
    }
    Ok(match depth {
        BitDepth::Sixteen => Samples::U16(decode_samples(bytes, u16::from_be_bytes)?.into()),
        BitDepth::ThirtyTwo => Samples::F32(decode_samples(bytes, f32::from_be_bytes)?.into()),
        _ => Samples::U8(copy(bytes)?.into()),
    })
}

fn decode_samples<T, const BYTES: usize>(
    bytes: &[u8],
    decode: impl Fn([u8; BYTES]) -> T,
) -> Result<Vec<T>, PsdError> {
    let source = bytes.as_chunks::<BYTES>().0;
    let mut out = Vec::new();
    reserve(&mut out, source.len())?;
    for chunk in source.chunks(4096) {
        check()?;
        out.extend(chunk.iter().copied().map(&decode));
        #[cfg(test)]
        NATIVE_SAMPLES_HOOK.with(|hook| {
            if let Some(hook) = hook.get() {
                hook(out.len());
            }
        });
    }
    check()?;
    Ok(out)
}

pub(crate) fn narrow_samples(samples: &pictura_core::Samples) -> Result<Vec<u8>, PsdError> {
    use pictura_core::Samples;

    if job::current().is_none() {
        return Ok(samples.narrow_to_u8());
    }
    let mut out = Vec::new();
    reserve(&mut out, samples.len())?;
    match samples {
        Samples::U8(plane) => append_plane(&mut out, plane)?,
        Samples::U16(plane) => narrow_native_plane(plane, &mut out, |sample| (sample >> 8) as u8)?,
        Samples::F32(plane) => narrow_native_plane(plane, &mut out, |sample| {
            (sample * 256.0).trunc().clamp(0.0, 255.0) as u8
        })?,
    }
    check()?;
    Ok(out)
}

fn narrow_native_plane<T: pictura_core::TileSample>(
    plane: &pictura_core::Plane<T>,
    out: &mut Vec<u8>,
    narrow: impl Fn(T) -> u8,
) -> Result<(), PsdError> {
    let mut samples = [T::default(); 4096];
    for start in (0..plane.len()).step_by(samples.len()) {
        check()?;
        let count = (plane.len() - start).min(samples.len());
        plane.read_into(start, &mut samples[..count]);
        out.extend(samples[..count].iter().copied().map(&narrow));
    }
    Ok(())
}

pub(super) fn remove_sample_range(
    samples: &pictura_core::Samples,
    first: usize,
    count: usize,
) -> Result<pictura_core::Samples, PsdError> {
    use pictura_core::Samples;
    let second = first
        .checked_add(count)
        .filter(|&i| i <= samples.len())
        .ok_or_else(|| PsdError::Invalid("invalid sample range".into()))?;
    Ok(match samples {
        Samples::U8(plane) => Samples::U8(excluding(plane, first, second)?.into()),
        Samples::U16(plane) => Samples::U16(excluding(plane, first, second)?.into()),
        Samples::F32(plane) => Samples::F32(excluding(plane, first, second)?.into()),
    })
}

fn excluding<T: pictura_core::TileSample>(
    plane: &pictura_core::Plane<T>,
    first: usize,
    second: usize,
) -> Result<Vec<T>, PsdError> {
    let mut out = Vec::new();
    reserve(&mut out, plane.len() - (second - first))?;
    for range in [0..first, second..plane.len()] {
        for start in (range.start..range.end).step_by(4096) {
            check()?;
            let count = (range.end - start).min(4096);
            let dst = out.len();
            out.resize(dst + count, T::default());
            plane.read_into(start, &mut out[dst..]);
        }
    }
    Ok(out)
}

fn bad_zip() -> PsdError {
    PsdError::Unsupported("ZIP channel data".into())
}

#[cfg(test)]
thread_local! {
    pub(super) static NATIVE_SAMPLES_HOOK: std::cell::Cell<Option<fn(usize)>> = const {
        std::cell::Cell::new(None)
    };

    pub(super) static ZIP_CHUNK_HOOK: std::cell::Cell<Option<fn(usize)>> = const {
        std::cell::Cell::new(None)
    };
}
