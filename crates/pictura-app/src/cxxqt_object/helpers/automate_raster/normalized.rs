use std::fs::{File, OpenOptions};
use std::io::Read as _;
use std::path::Path;

use pictura_color::{Intent, Profile};
use pictura_core::memory::{governor, Reservation};

use super::{check_dimensions, probe, MAX_FILE_BYTES};

pub(in crate::cxxqt_object) struct DecodedRaster {
    pub rgba: Vec<u8>,
    pub width: u32,
    pub height: u32,
    pub exif: Option<Vec<u8>>,
    _reservation: Reservation<'static>,
}

/// Decode one admitted JPEG or PNG and report bad color or orientation metadata.
pub(in crate::cxxqt_object) fn decode_srgb(path: &Path) -> Result<DecodedRaster, String> {
    decode_with_profile_policy(path, true)
}

pub(in crate::cxxqt_object) fn decode_with_profile_policy(
    path: &Path,
    convert_profile: bool,
) -> Result<DecodedRaster, String> {
    decode(
        path,
        convert_profile,
        false,
        |_, _, _| Ok(()),
        super::super::decode_import,
    )
}

/// The callback sees the checked header, encoded size and decoder workspace
/// from the same handle the decoder will use. It can refuse before decoding.
pub(in crate::cxxqt_object) fn decode_srgb_with_admission(
    path: &Path,
    before_decode: impl FnOnce((u32, u32), u64, u64) -> Result<(), String>,
) -> Result<DecodedRaster, String> {
    decode(path, true, true, before_decode, super::super::decode_import)
}

fn decode(
    path: &Path,
    convert_profile: bool,
    keep_exif: bool,
    before_decode: impl FnOnce((u32, u32), u64, u64) -> Result<(), String>,
    decode_pixels: impl FnOnce(&[u8]) -> Option<(Vec<u8>, u32, u32)>,
) -> Result<DecodedRaster, String> {
    let extension = path
        .extension()
        .and_then(|part| part.to_str())
        .unwrap_or_default();
    let mut file = open_source(path).map_err(|error| error.to_string())?;
    let metadata = file.metadata().map_err(|error| error.to_string())?;
    if !metadata.is_file() || metadata.len() > MAX_FILE_BYTES {
        return Err("The input is not a regular file or exceeds 32 MiB.".into());
    }
    let file_size = usize::try_from(metadata.len()).map_err(|error| error.to_string())?;
    let _input = governor()
        .reserve(metadata.len(), "Automate photo input")
        .map_err(|error| error.to_string())?;
    let mut bytes = Vec::new();
    bytes
        .try_reserve_exact(file_size)
        .map_err(|error| error.to_string())?;
    bytes.resize(file_size, 0);
    file.read_exact(&mut bytes)
        .map_err(|error| error.to_string())?;
    if file.read(&mut [0]).map_err(|error| error.to_string())? != 0 {
        return Err("The image size changed while reading.".into());
    }
    let (width, height) = probe(&bytes, extension)?;
    // The overlap includes format scratch, packed pixels, profile conversion,
    // a second image for orientation, and Qt's format conversion.
    let workspace = u64::from(width)
        .checked_mul(u64::from(height))
        .and_then(|pixels| pixels.checked_mul(48))
        .and_then(|bytes| bytes.checked_add(64 * 1024 * 1024))
        .ok_or("Photo workspace size overflow.")?;
    before_decode((width, height), metadata.len(), workspace)?;
    let reservation = governor()
        .reserve(workspace, "Automate photo decode")
        .map_err(|error| error.to_string())?;
    let info = ImageInfo::inspect(&bytes)?;
    let rotation = info.exif.map(orientation).transpose()?.unwrap_or(1);
    let exif = if keep_exif {
        info.exif
            .filter(|data| data.len() <= 1024 * 1024)
            .map(<[u8]>::to_vec)
    } else {
        None
    };
    let embedded_profile = if convert_profile {
        info.profile(&bytes)?
    } else {
        None
    };
    let (mut rgba, actual_width, actual_height) =
        decode_pixels(&bytes).ok_or("Could not decode image.")?;
    check_dimensions((width, height), (actual_width, actual_height))?;
    if let Some(profile) = embedded_profile {
        rgba = to_srgb(rgba, width, height, &profile)?;
    }
    let (rgba, width, height) = orient(rgba, width, height, rotation);
    Ok(DecodedRaster {
        rgba,
        width,
        height,
        exif,
        _reservation: reservation,
    })
}

pub(in crate::cxxqt_object) fn photo_extension(path: &Path) -> bool {
    path.extension()
        .and_then(|part| part.to_str())
        .is_some_and(|suffix| {
            ["png", "jpg", "jpeg", "jpe"]
                .iter()
                .any(|allowed| suffix.eq_ignore_ascii_case(allowed))
        })
}

pub(in crate::cxxqt_object) fn photo_folder(
    folder: &Path,
    maximum: usize,
    cancelled: &std::sync::atomic::AtomicBool,
) -> Result<Vec<std::path::PathBuf>, String> {
    use std::sync::atomic::Ordering;
    let mut entries = Vec::new();
    for entry in std::fs::read_dir(folder).map_err(|error| error.to_string())? {
        if cancelled.load(Ordering::Acquire) {
            return Err("Photo collection cancelled.".into());
        }
        let entry = entry.map_err(|error| error.to_string())?;
        let native_name = entry.file_name();
        let name = native_name.to_string_lossy();
        let path = entry.path();
        if !name.starts_with('.')
            && photo_extension(&path)
            && entry
                .file_type()
                .map_err(|error| error.to_string())?
                .is_file()
        {
            if entries.len() == maximum {
                return Err(format!(
                    "The folder contains more than {maximum} supported images."
                ));
            }
            entries.push((name.to_lowercase(), native_name, path));
        }
    }
    entries.sort_unstable_by(|a, b| (&a.0, &a.1).cmp(&(&b.0, &b.1)));
    Ok(entries.into_iter().map(|(_, _, path)| path).collect())
}

pub(in crate::cxxqt_object) struct OrientedRaster {
    pub rgba: Vec<u8>,
    pub width: u32,
    pub height: u32,
    pub icc: Option<Vec<u8>>,
    pub exif: Option<Vec<u8>>,
}

/// Decode oriented pixels while retaining the validated, ordered ICC bytes.
pub(in crate::cxxqt_object) fn decode_oriented_with_profile(
    bytes: &[u8],
    extension: &str,
) -> Result<OrientedRaster, String> {
    let (width, height) = probe(bytes, extension)?;
    let info = ImageInfo::inspect(bytes)?;
    let rotation = info.exif.map(orientation).transpose()?.unwrap_or(1);
    let exif = if bytes.starts_with(&[0xff, 0xd8]) {
        info.exif.and_then(pictura_codec::imported_jpeg_exif)
    } else {
        info.exif.map(normalized_exif).transpose()?
    };
    let icc = info.profile_bytes(bytes)?;
    if let Some(ref profile) = icc {
        let channels = Profile::from_icc(profile)
            .map_err(|error| error.to_string())?
            .channels();
        if !matches!(channels, Some(1 | 3)) || channels != encoded_profile_channels(bytes) {
            return Err("The embedded color profile does not match the encoded image.".into());
        }
    }
    let (rgba, actual_width, actual_height) =
        super::super::decode_import(bytes).ok_or("Could not decode image.")?;
    check_dimensions((width, height), (actual_width, actual_height))?;
    let (rgba, width, height) = orient(rgba, width, height, rotation);
    Ok(OrientedRaster {
        rgba,
        width,
        height,
        icc,
        exif,
    })
}

fn encoded_profile_channels(bytes: &[u8]) -> Option<u8> {
    if bytes.starts_with(b"\x89PNG\r\n\x1a\n") {
        return match *bytes.get(25)? {
            0 | 4 => Some(1),
            2 | 3 | 6 => Some(3),
            _ => None,
        };
    }
    if !bytes.starts_with(&[0xff, 0xd8]) {
        return None;
    }
    let mut at = 2usize;
    while at < bytes.len() {
        if bytes[at] != 0xff {
            return None;
        }
        while bytes.get(at) == Some(&0xff) {
            at += 1;
        }
        let marker = *bytes.get(at)?;
        at += 1;
        if marker == 0xd9 || marker == 0xda || marker == 0 {
            return None;
        }
        if marker == 0x01 || (0xd0..=0xd8).contains(&marker) {
            continue;
        }
        let length = usize::from(u16::from_be_bytes([*bytes.get(at)?, *bytes.get(at + 1)?]));
        if length < 2 {
            return None;
        }
        let end = at.checked_add(length).filter(|end| *end <= bytes.len())?;
        if (0xc0..=0xcf).contains(&marker) && !matches!(marker, 0xc4 | 0xc8 | 0xcc) {
            let frame = bytes.get(at + 2..end)?;
            let count = usize::from(*frame.get(5)?);
            if frame.len() < 6 + 3 * count {
                return None;
            }
            return match count {
                1 => Some(1),
                3 => Some(3),
                _ => None,
            };
        }
        at = end;
    }
    None
}

fn open_source(path: &Path) -> std::io::Result<File> {
    let mut options = OpenOptions::new();
    options.read(true);
    #[cfg(unix)]
    {
        use std::os::unix::fs::OpenOptionsExt as _;
        options.custom_flags(libc::O_NONBLOCK | libc::O_NOFOLLOW);
    }
    options.open(path)
}

#[derive(Default)]
struct ImageInfo<'a> {
    exif: Option<&'a [u8]>,
    icc_png: bool,
    icc_jpeg: Vec<Option<&'a [u8]>>,
}

impl<'a> ImageInfo<'a> {
    fn inspect(bytes: &'a [u8]) -> Result<Self, &'static str> {
        let mut info = Self::default();
        if bytes.starts_with(b"\x89PNG\r\n\x1a\n") {
            let mut chunks = &bytes[8..];
            loop {
                let header = chunks.get(..8).ok_or("Invalid PNG chunks.")?;
                let count = u32::from_be_bytes(header[..4].try_into().unwrap()) as usize;
                let end = count.checked_add(8).ok_or("Invalid PNG chunk length.")?;
                let data = chunks.get(8..end).ok_or("Invalid PNG chunk length.")?;
                let next = end.checked_add(4).ok_or("Invalid PNG chunk length.")?;
                chunks = chunks.get(next..).ok_or("Missing PNG chunk checksum.")?;
                match &header[4..] {
                    b"eXIf" => info.add_exif(data)?,
                    b"iCCP" => {
                        if info.icc_png
                            || !data
                                .iter()
                                .position(|&byte| byte == 0)
                                .is_some_and(|separator| {
                                    separator > 0 && data.get(separator + 1) == Some(&0)
                                })
                        {
                            return Err("Invalid embedded PNG color profile.");
                        }
                        info.icc_png = true;
                    }
                    b"IEND" => return Ok(info),
                    _ => {}
                }
            }
        }
        let mut segments = &bytes[2..];
        loop {
            let Some(after_prefix) = segments.strip_prefix(&[0xff]) else {
                return Err("Invalid JPEG segments.");
            };
            let marker_at = after_prefix
                .iter()
                .position(|&byte| byte != 0xff)
                .ok_or("Missing JPEG marker.")?;
            let marker = after_prefix[marker_at];
            if marker == 0xda || marker == 0xd9 {
                return Ok(info);
            }
            let len_and_data = &after_prefix[marker_at + 1..];
            let length = len_and_data
                .get(..2)
                .ok_or("Missing JPEG segment length.")?;
            let length = usize::from(u16::from_be_bytes(length.try_into().unwrap()));
            let data = len_and_data
                .get(2..length)
                .ok_or("Invalid JPEG segment length.")?;
            segments = &len_and_data[length..];
            if let Some(exif) = data.strip_prefix(b"Exif\0\0").filter(|_| marker == 0xe1) {
                info.add_exif(exif)?;
            }
            if let Some(icc) = data
                .strip_prefix(b"ICC_PROFILE\0")
                .filter(|_| marker == 0xe2)
            {
                let [sequence, count, profile @ ..] = icc else {
                    return Err("Invalid embedded JPEG color profile.");
                };
                if *count == 0 || *sequence == 0 || sequence > count || profile.is_empty() {
                    return Err("Invalid embedded JPEG color profile.");
                }
                if info.icc_jpeg.is_empty() {
                    info.icc_jpeg.resize(usize::from(*count), None);
                }
                if info.icc_jpeg.len() != usize::from(*count)
                    || info.icc_jpeg[usize::from(*sequence) - 1]
                        .replace(profile)
                        .is_some()
                {
                    return Err("Invalid embedded JPEG color profile.");
                }
            }
        }
    }

    fn add_exif(&mut self, data: &'a [u8]) -> Result<(), &'static str> {
        if self.exif.replace(data).is_some() {
            return Err("Multiple EXIF blocks are unsupported.");
        }
        Ok(())
    }

    fn profile(self, source: &[u8]) -> Result<Option<Profile>, String> {
        self.profile_bytes(source)?
            .map(|icc| Profile::from_icc(&icc).map_err(|error| error.to_string()))
            .transpose()
    }

    fn profile_bytes(self, source: &[u8]) -> Result<Option<Vec<u8>>, String> {
        let icc = if self.icc_png {
            pictura_codec::probe_png_profile(source)
                .embedded
                .ok_or("The embedded PNG color profile is invalid.")?
        } else if !self.icc_jpeg.is_empty() {
            let segments = self
                .icc_jpeg
                .into_iter()
                .collect::<Option<Vec<_>>>()
                .ok_or("The embedded JPEG color profile is incomplete.")?;
            segments.concat()
        } else {
            return Ok(None);
        };
        Ok(Some(icc))
    }
}

fn orientation(tiff: &[u8]) -> Result<u8, &'static str> {
    let error = "Invalid embedded EXIF orientation.";
    let little = match tiff.get(..2) {
        Some(b"II") => true,
        Some(b"MM") => false,
        _ => return Err(error),
    };
    let short = |data: &[u8]| {
        let pair: [u8; 2] = data[..2].try_into().unwrap();
        if little {
            u16::from_le_bytes(pair)
        } else {
            u16::from_be_bytes(pair)
        }
    };
    let long = |data: &[u8]| {
        let word: [u8; 4] = data[..4].try_into().unwrap();
        if little {
            u32::from_le_bytes(word)
        } else {
            u32::from_be_bytes(word)
        }
    };
    if tiff.len() < 8 || short(&tiff[2..]) != 42 {
        return Err(error);
    }
    let offset = usize::try_from(long(&tiff[4..])).map_err(|_| error)?;
    let directory = tiff
        .get(offset..)
        .filter(|data| data.len() >= 2)
        .ok_or(error)?;
    let count = usize::from(short(directory));
    let entries = directory.get(2..2 + count * 12).ok_or(error)?;
    let mut turn = None;
    for entry in entries
        .as_chunks::<12>()
        .0
        .iter()
        .filter(|entry| short(entry.as_slice()) == 0x0112)
    {
        if short(&entry[2..]) != 3 || long(&entry[4..]) != 1 {
            return Err(error);
        }
        let value = short(&entry[8..]);
        if !(1..=8).contains(&value) || turn.replace(value as u8).is_some() {
            return Err(error);
        }
    }
    Ok(turn.unwrap_or(1))
}

/// Keep EXIF fields while marking already-oriented pixels as orientation 1.
fn normalized_exif(tiff: &[u8]) -> Result<Vec<u8>, &'static str> {
    orientation(tiff)?;
    let little = &tiff[..2] == b"II";
    let u16_at = |bytes: &[u8]| {
        let pair = [bytes[0], bytes[1]];
        if little {
            u16::from_le_bytes(pair)
        } else {
            u16::from_be_bytes(pair)
        }
    };
    let u32_at = |bytes: &[u8]| {
        let word = [bytes[0], bytes[1], bytes[2], bytes[3]];
        if little {
            u32::from_le_bytes(word)
        } else {
            u32::from_be_bytes(word)
        }
    };
    let offset = u32_at(&tiff[4..8]) as usize;
    let count = usize::from(u16_at(&tiff[offset..offset + 2]));
    let mut result = tiff.to_vec();
    for index in 0..count {
        let at = offset + 2 + index * 12;
        if u16_at(&tiff[at..at + 2]) == 0x0112 {
            let one = if little {
                1u16.to_le_bytes()
            } else {
                1u16.to_be_bytes()
            };
            result[at + 8..at + 10].copy_from_slice(&one);
        }
    }
    Ok(result)
}

fn to_srgb(
    mut rgba: Vec<u8>,
    width: u32,
    height: u32,
    profile: &Profile,
) -> Result<Vec<u8>, String> {
    let destination = Profile::srgb();
    let intent = Intent::RelativeColorimetric;
    match profile.channels() {
        Some(3) => pictura_color::convert(
            profile,
            &destination,
            &rgba,
            width,
            height,
            4,
            8,
            intent,
            false,
        )
        .map_err(|error| error.to_string()),
        Some(1) => {
            let pixels = rgba.as_chunks::<4>().0;
            if pixels.iter().any(|p| p[0] != p[1] || p[0] != p[2]) {
                return Err("A grayscale color profile cannot be applied to RGB pixels.".into());
            }
            let gray: Vec<_> = pixels.iter().map(|p| p[0]).collect();
            let rgb = pictura_color::convert_space(profile, &destination, &gray, intent, false)
                .map_err(|error| error.to_string())?;
            for (pixel, color) in rgba
                .as_chunks_mut::<4>()
                .0
                .iter_mut()
                .zip(rgb.as_chunks::<3>().0)
            {
                pixel[..3].copy_from_slice(color);
            }
            Ok(rgba)
        }
        _ => Err("Only RGB and grayscale embedded color profiles are supported.".into()),
    }
}

pub(in crate::cxxqt_object) fn orient<T: Copy + Default>(
    input: Vec<T>,
    width: u32,
    height: u32,
    orientation: u8,
) -> (Vec<T>, u32, u32) {
    if orientation == 1 {
        return (input, width, height);
    }
    let (w, h) = (width as usize, height as usize);
    let (output_w, output_h) = if orientation >= 5 { (h, w) } else { (w, h) };
    let mut output = vec![T::default(); input.len()];
    for (index, sample) in input.as_chunks::<4>().0.iter().enumerate() {
        let (x, y) = (index % w, index / w);
        let (sx, sy) = match orientation {
            2 => (w - 1 - x, y),
            3 => (w - 1 - x, h - 1 - y),
            4 => (x, h - 1 - y),
            5 => (y, x),
            6 => (h - 1 - y, x),
            7 => (h - 1 - y, w - 1 - x),
            8 => (y, w - 1 - x),
            _ => unreachable!("checked EXIF orientation"),
        };
        let at = (sy * output_w + sx) * 4;
        output[at..at + 4].copy_from_slice(sample);
    }
    (output, output_w as u32, output_h as u32)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn applies_every_exif_orientation() {
        let image: Vec<_> = (0..6).flat_map(|val| [val, 0, 0, 255]).collect();
        for (index, expected) in [
            [0, 1, 2, 3, 4, 5],
            [2, 1, 0, 5, 4, 3],
            [5, 4, 3, 2, 1, 0],
            [3, 4, 5, 0, 1, 2],
            [0, 3, 1, 4, 2, 5],
            [3, 0, 4, 1, 5, 2],
            [5, 2, 4, 1, 3, 0],
            [2, 5, 1, 4, 0, 3],
        ]
        .into_iter()
        .enumerate()
        {
            let (rgba, w, h) = orient(image.clone(), 3, 2, index as u8 + 1);
            assert_eq!((w, h), if index < 4 { (3, 2) } else { (2, 3) });
            assert_eq!(
                rgba.as_chunks::<4>()
                    .0
                    .iter()
                    .map(|px| px[0])
                    .collect::<Vec<_>>(),
                expected
            );
        }
    }

    #[test]
    fn gallery_rejects_unusable_metadata() {
        let mut exif = *b"II\x2a\0\x08\0\0\0\x01\0\x12\x01\x03\0\x01\0\0\0\x06\0\0\0";
        assert_eq!(orientation(&exif), Ok(6));
        exif[18] = 9;
        assert!(orientation(&exif).is_err());
        assert!(orientation(&exif[..12]).is_err());
        let jpeg = b"\xff\xd8\xff\xe2\0\x11ICC_PROFILE\0\x01\x01x\xff\xda";
        assert!(ImageInfo::inspect(jpeg).unwrap().profile(jpeg).is_err());
    }
}

#[cfg(test)]
mod admission_tests {
    use super::*;

    #[test]
    fn photomerge_decoder_refusal_and_shape_change() {
        let path = std::env::temp_dir().join(format!(
            "pictura-photomerge-admission-{}.png",
            std::process::id()
        ));
        struct Remove(std::path::PathBuf);
        impl Drop for Remove {
            fn drop(&mut self) {
                let _ = std::fs::remove_file(&self.0);
            }
        }
        let _cleanup = Remove(path.clone());
        let bytes = pictura_codec::encode_png_rgba(&[50, 60, 70, 255], 1, 1).unwrap();
        std::fs::write(&path, &bytes).unwrap();

        let refused = decode(
            &path,
            true,
            true,
            |size, _, _| {
                assert_eq!(size, (1, 1));
                Err("Fixture refused before decode.".into())
            },
            |_| panic!("decoder invoked after refusal"),
        );
        assert_eq!(
            refused.err().as_deref(),
            Some("Fixture refused before decode.")
        );

        let changed = decode(
            &path,
            true,
            true,
            |_, _, _| Ok(()),
            |same_bytes| {
                assert_eq!(same_bytes, &bytes);
                Some((vec![0; 8], 2, 1))
            },
        );
        assert_eq!(
            changed.err().as_deref(),
            Some("Decoded dimensions differ from the input header.")
        );

        std::fs::write(&path, b"not a PNG").unwrap();
        let malformed = decode(
            &path,
            true,
            true,
            |_, _, _| panic!("malformed signature reached decode admission"),
            |_| panic!("malformed signature reached decoder"),
        );
        assert!(malformed.is_err());
    }
}
