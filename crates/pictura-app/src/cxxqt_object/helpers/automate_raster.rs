//! Shared practical image limits for Automate folder sources.

mod normalized;
pub(in crate::cxxqt_object) use normalized::{
    decode_oriented_unconverted, decode_oriented_with_profile, decode_srgb,
    decode_srgb_with_admission, decode_with_profile_policy, photo_extension, photo_folder,
    DecodedRaster,
};

pub(in crate::cxxqt_object) const MAX_SOURCE_PIXELS: u64 = 16_000_000;
pub(in crate::cxxqt_object) const MAX_FILE_BYTES: u64 = 32 * 1024 * 1024;

/// Read one regular file through a single handle, refusing oversized input.
pub(in crate::cxxqt_object) fn read(path: &std::path::Path) -> Result<Vec<u8>, &'static str> {
    super::safe_io::read_regular_capped(path, MAX_FILE_BYTES).map_err(|error| match error.kind() {
        std::io::ErrorKind::InvalidData => {
            "The input is not a regular file, changed during reading, or exceeds 32 MiB."
        }
        std::io::ErrorKind::OutOfMemory => "Not enough memory to read image input.",
        _ => "Could not read image input.",
    })
}

/// Require the declared size to fit the subset before invoking a decoder.
pub(in crate::cxxqt_object) fn probe(
    bytes: &[u8],
    extension: &str,
) -> Result<(u32, u32), &'static str> {
    if bytes.len() as u64 > MAX_FILE_BYTES {
        return Err("The input exceeds 32 MiB.");
    }
    let expected = if extension.eq_ignore_ascii_case("png") {
        pictura_codec::ImageFormat::Png
    } else if ["jpg", "jpeg", "jpe"]
        .iter()
        .any(|e| extension.eq_ignore_ascii_case(e))
    {
        pictura_codec::ImageFormat::Jpeg
    } else {
        return Err("Only PNG and JPEG files are currently supported.");
    };
    let budget = pictura_codec::ImageBudget {
        max_dimension: 8192,
        max_alloc_bytes: MAX_SOURCE_PIXELS * 4,
        ..pictura_codec::ImageBudget::default()
    };
    let probe = pictura_codec::probe_image(bytes, budget)
        .map_err(|_| "Invalid or oversized image input.")?;
    if probe.format != expected {
        return Err("The input format does not match its filename.");
    }
    if u64::from(probe.width)
        .checked_mul(u64::from(probe.height))
        .is_none_or(|n| n == 0 || n > MAX_SOURCE_PIXELS)
    {
        return Err("The image exceeds 16 million pixels.");
    }
    Ok((probe.width, probe.height))
}

/// The decoder may not return a different shape than the admitted header.
pub(in crate::cxxqt_object) fn check_dimensions(
    expected: (u32, u32),
    actual: (u32, u32),
) -> Result<(), &'static str> {
    if expected == actual {
        Ok(())
    } else {
        Err("Decoded dimensions differ from the input header.")
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn probe_binds_decoding_to_capped_bytes() {
        let first = pictura_codec::encode_png_rgba(&[255, 0, 0, 255], 1, 1).unwrap();
        let second = pictura_codec::encode_png_rgba(&[0; 8], 2, 1).unwrap();
        let path =
            std::env::temp_dir().join(format!("pictura-automate-probe-{}.png", std::process::id()));
        std::fs::write(&path, &first).unwrap();
        let bytes = read(&path).unwrap();
        std::fs::write(&path, &second).unwrap();
        assert_eq!(probe(&bytes, "png").unwrap(), (1, 1));
        let (pixels, width, height) = super::super::decode_import(&bytes).unwrap();
        assert_eq!((width, height), (1, 1));
        assert_eq!(&pixels[..4], &[255, 0, 0, 255]);
        assert_eq!(probe(&read(&path).unwrap(), "png").unwrap(), (2, 1));
        assert!(probe(&bytes, "jpg").is_err());
        let mut oversized = bytes.clone();
        oversized[16..20].copy_from_slice(&8193u32.to_be_bytes());
        assert!(probe(&oversized, "png").is_err());
        oversized[16..20].copy_from_slice(&4001u32.to_be_bytes());
        oversized[20..24].copy_from_slice(&4000u32.to_be_bytes());
        assert!(probe(&oversized, "png").is_err());
        assert!(check_dimensions((1, 1), (2, 1)).is_err());
        assert!(check_dimensions((1, 1), (1, 1)).is_ok());
        let oversized_file = std::fs::OpenOptions::new().write(true).open(&path).unwrap();
        oversized_file.set_len(MAX_FILE_BYTES + 1).unwrap();
        drop(oversized_file);
        assert!(read(&path).is_err());
        std::fs::remove_file(path).unwrap();
    }
}
