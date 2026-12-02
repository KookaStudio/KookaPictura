//! The working RGB preview of a flat Multichannel plate document.

use std::sync::Arc;

use pictura_core::job::JobProgress;
use pictura_core::{Document, PixelBuffer, Plane, TILE};

use crate::error::PsdError;

use crate::image_resources::{display_info, ChannelDisplayInfo, SPOT_CHANNEL_MODE};

/// Complete missing display entries once on import, so channel deletion and
/// subsequent saves keep each plate's fallback identity and colour.
pub(crate) fn complete_plate_display(doc: &mut Document) {
    let mut display = display_info(doc);
    if display.len() >= doc.channels.len() {
        return;
    }
    let names = crate::alpha_names(doc);
    for index in display.len()..doc.channels.len() {
        let color: [u8; 3] = match names
            .get(index)
            .map(|name| name.to_ascii_lowercase())
            .as_deref()
        {
            Some("cyan") => [0, 255, 255],
            Some("magenta") => [255, 0, 255],
            Some("yellow") => [255, 255, 0],
            _ => [0, 0, 0],
        };
        display.push(ChannelDisplayInfo {
            color_space: 0,
            components: [color[0], color[1], color[2], 0].map(|v| u16::from(v) * 257),
            opacity: 100,
            mode: SPOT_CHANNEL_MODE,
        });
    }
    crate::set_display_info(doc, &display);
}

/// Preview the named spot plates over white with the registered Spot dot gain.
/// The stored channel samples and DisplayInfo remain authoritative for output.
pub fn multichannel_preview(doc: &Document) -> PixelBuffer {
    multichannel_preview_with(doc, crate::registered_dot_gain().as_ref())
}

/// [`multichannel_preview`] with an explicit dot-gain lookup (ink amount →
/// shown ink amount); `None` shows each plate's ink unchanged.
pub fn multichannel_preview_with(doc: &Document, dot_gain: Option<&[u8; 256]>) -> PixelBuffer {
    preview_impl(doc, dot_gain, None).expect("unscoped plate preview")
}

pub(crate) fn multichannel_preview_cancellable(doc: &Document) -> Result<PixelBuffer, PsdError> {
    let job = pictura_core::job::current();
    preview_impl(doc, crate::registered_dot_gain().as_ref(), job.as_ref())
}

fn preview_impl(
    doc: &Document,
    dot_gain: Option<&[u8; 256]>,
    job: Option<&Arc<JobProgress>>,
) -> Result<PixelBuffer, PsdError> {
    let check = || {
        if job.is_some_and(|job| job.cancelled()) {
            Err(PsdError::Cancelled)
        } else {
            Ok(())
        }
    };
    check()?;
    // Stored plate samples are ink-inverted: 255 is no ink.
    let gained: [u8; 256] = std::array::from_fn(|sample| match dot_gain {
        Some(lut) => 255 - lut[255 - sample],
        None => sample as u8,
    });
    let width = doc.width as usize;
    let height = doc.height as usize;
    let pixels = width * height;
    let display = display_info(doc);
    let inks: Vec<_> = doc
        .channels
        .iter()
        .zip(&display)
        .filter(|(channel, info)| info.mode == SPOT_CHANNEL_MODE && channel.data.len() == pixels)
        .map(|(channel, info)| {
            (
                &channel.data,
                preview_rgb(info),
                u32::from(info.opacity.min(100)),
            )
        })
        .collect();
    let mut preview = if let Some(job) = job {
        Plane::filled_cancellable(width, height, 3, 255u8, || job.cancelled())
            .ok_or(PsdError::Cancelled)?
    } else {
        Plane::filled(width, height, 3, 255u8)
    };
    let chunk = if job.is_some() {
        width.min(4096).max(1)
    } else {
        width.max(1)
    };
    let mut shown = [vec![255u8; chunk], vec![255u8; chunk], vec![255u8; chunk]];
    let mut samples = vec![0u8; chunk];
    for y in 0..height {
        for left in (0..width).step_by(chunk) {
            check()?;
            let right = (left + chunk).min(width);
            let count = right - left;
            for row in &mut shown {
                row[..count].fill(255);
            }
            for (plane, color, opacity) in &inks {
                check()?;
                plane.read_into(y * width + left, &mut samples[..count]);
                for sample in &mut samples[..count] {
                    *sample = gained[usize::from(*sample)];
                }
                for (row, color) in shown.iter_mut().zip(color) {
                    let absorb = (255 - u32::from(*color)) * opacity;
                    for (out, &sample) in row[..count].iter_mut().zip(&samples[..count]) {
                        let transmittance =
                            255 - ((255 - u32::from(sample)) * absorb + 12_750) / 25_500;
                        *out = (u32::from(*out) * transmittance / 255) as u8;
                    }
                }
            }
            for (channel, row) in shown.iter().enumerate() {
                let at = channel * height + y;
                preview.write_rect_from(left..right, at..at + 1, width, &row[..count]);
            }
            #[cfg(test)]
            if job.is_some() {
                PLATE_CHUNK_HOOK.with(|hook| {
                    if let Some(hook) = hook.get() {
                        hook(y * width + right);
                    }
                });
            }
        }
        let row_end = y + 1;
        if job.is_some() && (row_end.is_multiple_of(TILE) || row_end == height) {
            let row_start = y / TILE * TILE;
            for channel in 0..3 {
                let top = channel * height + row_start;
                let bottom = channel * height + row_end;
                for left in (0..width).step_by(TILE) {
                    check()?;
                    preview.settle_rect(left..(left + TILE).min(width), top..bottom);
                }
            }
        }
    }
    check()?;
    if job.is_none() {
        preview.settle();
    }
    Ok(PixelBuffer {
        width: doc.width,
        height: doc.height,
        channels: 3,
        data: preview,
    })
}

#[cfg(test)]
thread_local! {
    static PLATE_CHUNK_HOOK: std::cell::Cell<Option<fn(usize)>> = const {
        std::cell::Cell::new(None)
    };
}

pub(crate) fn preview_rgb(info: &ChannelDisplayInfo) -> [u8; 3] {
    let [a, b, c, d] = info.components.map(|component| (component >> 8) as u8);
    match info.color_space {
        0 => [a, b, c],
        2 => [a, b, c].map(|component| (u16::from(component) * u16::from(d) / 255) as u8),
        // ponytail: unfamiliar ink colour spaces preview as black.
        _ => [0; 3],
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{job, BitDepth, Channel, ColorMode};

    #[test]
    fn cancelled_multichannel_preview_discards_partial_output() {
        let (width, height) = (4_113, TILE as u32 + 11);
        let mut doc = Document::new(width, height, ColorMode::Rgb, BitDepth::Eight);
        for id in 0..3 {
            doc.channels.push(Channel {
                id,
                data: (0..width * height)
                    .map(|p| ((p * 19 + 43 * id as u32) % 251) as u8)
                    .collect::<Vec<_>>()
                    .into(),
            });
        }
        let infos = (0..3)
            .map(|i| ChannelDisplayInfo {
                color_space: 0,
                components: std::array::from_fn(|c| if c == i { 0 } else { u16::MAX }),
                opacity: 60 + i as u16 * 10,
                mode: SPOT_CHANNEL_MODE,
            })
            .collect::<Vec<_>>();
        crate::set_display_info(&mut doc, &infos);
        let expected = multichannel_preview(&doc);
        let on = JobProgress::new();
        assert_eq!(
            job::scope(&on, || multichannel_preview_cancellable(&doc)).unwrap(),
            expected
        );

        let stopped = JobProgress::new();
        let partial = job::scope(&stopped, || {
            PLATE_CHUNK_HOOK.with(|hook| {
                hook.set(Some(|completed| {
                    assert_eq!(completed, 4096);
                    job::current().expect("scoped plate composition").cancel();
                }))
            });
            let result = multichannel_preview_cancellable(&doc);
            PLATE_CHUNK_HOOK.with(|hook| hook.set(None));
            result
        });
        assert!(matches!(partial, Err(PsdError::Cancelled)));
    }
}
