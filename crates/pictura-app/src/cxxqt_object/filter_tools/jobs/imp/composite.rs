//! Cancellable composite preparation for staged filter commits.

use pictura_core::{Document, PixelBuffer, PsdRect};
use pictura_error::{Error, ErrorCode};

fn zeroed(width: u32, height: u32, channels: u8) -> Result<PixelBuffer, Error> {
    let len = (width as usize)
        .checked_mul(height as usize)
        .and_then(|n| n.checked_mul(channels as usize))
        .ok_or_else(|| Error::new(ErrorCode::Host, "composite size overflow"))?;
    let mut data = Vec::new();
    data.try_reserve_exact(len)
        .map_err(|error| Error::new(ErrorCode::Host, error.to_string()))?;
    while data.len() < len {
        super::check_job(if data.is_empty() {
            "composite-allocate-start"
        } else {
            "composite-allocate"
        })?;
        data.resize(data.len().saturating_add(4096).min(len), 0u8);
    }
    Ok(PixelBuffer {
        width,
        height,
        channels,
        data: data.into(),
    })
}

pub(in crate::cxxqt_object) fn composite(
    doc: &Document,
    rect: PsdRect,
) -> Result<PixelBuffer, Error> {
    let width = rect.width().max(0) as usize;
    let height = rect.height().max(0) as usize;
    let mut result = zeroed(width as u32, height as u32, 4)?;
    let token = pictura_core::job::current();
    let mut stopped = false;
    pictura_render::stream_composite(doc, rect, 16, |offset, band| {
        if token.as_ref().is_some_and(|job| job.cancelled()) {
            stopped = true;
            return;
        }
        let rows = band.height as usize;
        let band_plane = width * rows;
        let dest_plane = width * height;
        let destination = result.data.as_mut_slice();
        for channel in 0..4 {
            let start = channel * dest_plane + offset as usize * width;
            for (i, dst) in destination[start..start + band_plane]
                .chunks_mut(4096)
                .enumerate()
            {
                if token.as_ref().is_some_and(|job| job.cancelled()) {
                    stopped = true;
                    return;
                }
                band.data.read_into(channel * band_plane + i * 4096, dst);
            }
        }
        if super::check_job("composite-band").is_err() {
            stopped = true;
        }
    });
    if stopped || token.as_ref().is_some_and(|job| job.cancelled()) {
        super::check_job("composite-cancelled")?;
    }
    Ok(result)
}

pub(in crate::cxxqt_object) fn display(
    doc: &Document,
    buffer: &PixelBuffer,
) -> Result<PixelBuffer, Error> {
    if doc.source.working_profile().is_none() {
        return Ok(buffer.clone());
    }
    let pixels = buffer.pixel_count();
    let mut result = zeroed(buffer.width, buffer.height, buffer.channels)?;
    // The display transform is pixelwise, without dither. Linear chunks also
    // bound the transform when one PSB scanline is wider than a work unit.
    for offset in (0..pixels).step_by(4096) {
        super::check_job(if offset == 0 {
            "color-start"
        } else {
            "color-band"
        })?;
        let count = (pixels - offset).min(4096);
        let mut chunk = zeroed(count as u32, 1, buffer.channels)?;
        for (channel, out) in chunk
            .data
            .as_mut_slice()
            .chunks_exact_mut(count)
            .enumerate()
        {
            buffer.data.read_into(channel * pixels + offset, out);
        }
        let converted = pictura_codec::buffer_to_srgb(doc, &chunk);
        for channel in 0..buffer.channels as usize {
            let start = channel * pixels + offset;
            converted.data.read_into(
                channel * count,
                &mut result.data.as_mut_slice()[start..start + count],
            );
        }
    }
    super::check_job("color-finished")?;
    Ok(result)
}

fn prepare_tiled_composite(doc: &mut Document) -> Result<(), Error> {
    if !doc.composite_is_authoritative()
        || doc.composite.width != doc.width
        || doc.composite.height != doc.height
    {
        return Ok(());
    }
    let (width, height) = (doc.width as usize, doc.height as usize);
    let channels = doc.composite.channels as usize;
    if width == 0 || height == 0 || doc.composite.data.geometry() == Some((width, height, channels))
    {
        return Ok(());
    }
    let source = doc.composite.data.clone();
    let mut initialized = false;
    let tiled = pictura_core::Plane::filled_cancellable(width, height, channels, 0u8, || {
        let stage = if std::mem::replace(&mut initialized, true) {
            "composite-retile-allocate"
        } else {
            "composite-retile-allocate-start"
        };
        super::check_job(stage).is_err()
    });
    let Some(mut tiled) = tiled else {
        super::check_job("composite-retile-cancelled")?;
        return Err(Error::new(
            ErrorCode::Host,
            "the composite tile grid is too large",
        ));
    };
    let mut scratch = vec![0u8; width.min(pictura_core::TILE) * height.min(pictura_core::TILE)];
    let mut completed = 0usize;
    for channel in 0..channels {
        for top in (0..height).step_by(pictura_core::TILE) {
            for left in (0..width).step_by(pictura_core::TILE) {
                super::check_job(if completed == 0 {
                    "composite-retile-start"
                } else {
                    "composite-retile"
                })?;
                let tile_w = (width - left).min(pictura_core::TILE);
                let tile_h = (height - top).min(pictura_core::TILE);
                let rows = channel * height + top..channel * height + top + tile_h;
                let data = &mut scratch[..tile_w * tile_h];
                for (row, dst) in data.chunks_mut(tile_w).enumerate() {
                    source.read_into((channel * height + top + row) * width + left, dst);
                }
                tiled.write_rect_from(left..left + tile_w, rows.clone(), width, data);
                tiled.settle_rect(left..left + tile_w, rows);
                completed += 1;
            }
        }
    }
    super::check_job("composite-retile-finished")?;
    doc.composite
        .edit_data(|data| *data = tiled)
        .map_err(|error| Error::new(ErrorCode::Host, error.to_string()))?;
    Ok(())
}

pub(super) fn patch(doc: &mut Document, buffer: &PixelBuffer, x: i32, y: i32) -> Result<(), Error> {
    prepare_tiled_composite(doc)?;
    let width = buffer.width as usize;
    let height = buffer.height as usize;
    let source_plane = width * height;
    let token = pictura_core::job::current();
    for top in (0..height).step_by(16) {
        super::check_job("composite-patch")?;
        let rows = (height - top).min(16);
        let band_plane = width * rows;
        let mut band = zeroed(buffer.width, rows as u32, buffer.channels)?;
        for channel in 0..buffer.channels as usize {
            for (i, dst) in band.data.as_mut_slice()
                [channel * band_plane..(channel + 1) * band_plane]
                .chunks_mut(4096)
                .enumerate()
            {
                if token.as_ref().is_some_and(|job| job.cancelled()) {
                    return Err(Error::new(ErrorCode::Cancelled, "the filter was cancelled"));
                }
                buffer
                    .data
                    .read_into(channel * source_plane + top * width + i * 4096, dst);
            }
        }
        pictura_render::DocumentComposite::new(doc).patch(&band, x, y + top as i32);
    }
    super::check_job("composite-patched")
}

pub(super) fn store(doc: &mut Document, buffer: &PixelBuffer) -> Result<(), Error> {
    if doc.source.multichannel_plates()
        || !doc.composite_is_authoritative()
        || doc.mode == pictura_core::ColorMode::Rgb
        || doc.composite.width != doc.width
        || doc.composite.height != doc.height
    {
        super::check_job("composite-store")?;
        pictura_render::DocumentComposite::new(doc).store(buffer);
        return super::check_job("composite-stored");
    }
    let plane = doc.width as usize * doc.height as usize;
    let channels = doc.composite.channels as usize;
    let mut staged = zeroed(doc.width, doc.height, channels as u8)?;
    let data = staged.data.as_mut_slice();
    for channel in 0..channels.min(buffer.channels as usize) {
        for (i, dst) in data[channel * plane..(channel + 1) * plane]
            .chunks_mut(4096)
            .enumerate()
        {
            super::check_job("composite-store-copy")?;
            buffer.data.read_into(channel * plane + i * 4096, dst);
        }
    }
    super::check_job("composite-store-swap")?;
    doc.composite
        .replace(staged)
        .map_err(|error| Error::new(ErrorCode::Host, error.to_string()))?;
    Ok(())
}
