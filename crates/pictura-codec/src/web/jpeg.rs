//! Streaming RGB JPEG output for generated web files.

use std::io::{self, Write};

/// Write packed 8-bit RGB pixels through the caller's writer.
pub fn write_jpeg_rgb(
    out: impl Write,
    pixels: &[u8],
    width: u32,
    height: u32,
    quality: u8,
) -> io::Result<()> {
    let length = u64::from(width)
        .checked_mul(u64::from(height))
        .and_then(|size| size.checked_mul(3));
    if width == 0
        || height == 0
        || length != u64::try_from(pixels.len()).ok()
        || !(1..=100).contains(&quality)
    {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "invalid RGB JPEG input",
        ));
    }
    image::codecs::jpeg::JpegEncoder::new_with_quality(out, quality)
        .encode(pixels, width, height, image::ExtendedColorType::Rgb8)
        .map_err(io::Error::other)
}
