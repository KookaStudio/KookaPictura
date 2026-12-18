//! Adobe Color Book (`.acb`) spot-color libraries and the shared book registry.
//!
//! The decoder reads the documented `8BCB` version-1 layout: big-endian header
//! strings in UTF-16BE, RGB/CMYK/Lab color records, optional dummy padding
//! records, and the CS-era trailing `spflspot`/`spflproc` identifier. Color
//! values are normalized to CIELAB (D50) so books can be searched by nearest
//! color regardless of their source model. No third-party book data is bundled;
//! the sample books under `assets/color-books/` are original project assets.

use std::fmt;

use crate::model;
use crate::{Intent, Profile, SpaceTransform};

const MAX_BOOK_BYTES: usize = 128 * 1024 * 1024;
const MAX_BOOK_ENTRIES: usize = 100_000;
const MAX_STRING_UNITS: usize = 65_535;

const STUDIO_BOOK: &[u8] = include_bytes!("../../../assets/color-books/pictura-studio.acb");
const PRINT_BOOK: &[u8] = include_bytes!("../../../assets/color-books/pictura-print.acb");

/// The source color model of an Adobe color book.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum BookColorModel {
    Rgb,
    Cmyk,
    Lab,
}

impl BookColorModel {
    fn from_id(id: u16) -> Option<Self> {
        match id {
            0 => Some(Self::Rgb),
            2 => Some(Self::Cmyk),
            7 => Some(Self::Lab),
            _ => None,
        }
    }

    fn component_bytes(self) -> usize {
        match self {
            Self::Rgb | Self::Lab => 3,
            Self::Cmyk => 4,
        }
    }
}

/// Whether a book is marked as a spot or process catalog.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SpotKind {
    Unspecified,
    Spot,
    Process,
}

/// One ink in a color book. `value` is CIE L*a*b* (D50): L 0–100, a/b −128…127.
#[derive(Debug, Clone, PartialEq)]
pub struct SpotEntry {
    pub ink_number: String,
    pub name: String,
    pub value: [f32; 3],
}

/// A decoded Adobe color book.
#[derive(Debug, Clone, PartialEq)]
pub struct SpotBook {
    pub id: u16,
    pub name: String,
    pub description: String,
    pub color_model: BookColorModel,
    pub spot: SpotKind,
    pub page_size: u16,
    pub page_key: u16,
    pub entries: Vec<SpotEntry>,
}

impl SpotBook {
    /// The entry whose Lab value is nearest to `lab`, by squared CIELAB
    /// distance. Returns `None` for an empty book.
    pub fn nearest(&self, lab: [f32; 3]) -> Option<&SpotEntry> {
        self.nearest_index(lab).map(|index| &self.entries[index])
    }

    /// The index of the entry nearest to `lab`, or `None` for an empty book.
    pub fn nearest_index(&self, lab: [f32; 3]) -> Option<usize> {
        let mut best: Option<(usize, f64)> = None;
        for (index, entry) in self.entries.iter().enumerate() {
            let d = [0, 1, 2]
                .iter()
                .map(|&c| {
                    let delta = f64::from(entry.value[c]) - f64::from(lab[c]);
                    delta * delta
                })
                .sum::<f64>();
            if best.is_none_or(|(_, current)| d < current) {
                best = Some((index, d));
            }
        }
        best.map(|(index, _)| index)
    }
}

/// Why an `.acb` file could not be decoded.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum LibraryError {
    TooLarge,
    Truncated,
    InvalidSignature,
    UnsupportedVersion(u16),
    UnsupportedColorModel(u16),
    InvalidString,
    TooManyEntries,
    TrailingData,
}

impl fmt::Display for LibraryError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::TooLarge => write!(f, "color book exceeds the byte limit"),
            Self::Truncated => write!(f, "truncated color book"),
            Self::InvalidSignature => write!(f, "not an Adobe color book"),
            Self::UnsupportedVersion(version) => {
                write!(f, "unsupported color book version {version}")
            }
            Self::UnsupportedColorModel(model) => {
                write!(f, "unsupported color book color model {model}")
            }
            Self::InvalidString => write!(f, "invalid color book string"),
            Self::TooManyEntries => write!(f, "color book has too many entries"),
            Self::TrailingData => write!(f, "unexpected bytes after color book records"),
        }
    }
}

impl std::error::Error for LibraryError {}

/// Decode an Adobe Color Book (`.acb`, version 1). Dummy padding records with
/// an empty name are skipped; header localization keys (`$$$/...=text`) are
/// reduced to their default text, and `^R`/`^C`/`^T` become ®/©/™.
pub fn decode_acb(bytes: &[u8]) -> Result<SpotBook, LibraryError> {
    if bytes.len() > MAX_BOOK_BYTES {
        return Err(LibraryError::TooLarge);
    }
    let mut reader = Reader::new(bytes);
    if reader.take(4)? != b"8BCB" {
        return Err(LibraryError::InvalidSignature);
    }
    let version = reader.u16()?;
    if version != 1 {
        return Err(LibraryError::UnsupportedVersion(version));
    }
    let id = reader.u16()?;
    let name = resolve_label(&reader.string()?);
    let prefix = resolve_label(&reader.string()?);
    let suffix = resolve_label(&reader.string()?);
    let description = resolve_label(&reader.string()?);
    let color_count = reader.u16()?;
    let page_size = reader.u16()?;
    let page_key = reader.u16()?;
    let model_id = reader.u16()?;
    let color_model =
        BookColorModel::from_id(model_id).ok_or(LibraryError::UnsupportedColorModel(model_id))?;
    if usize::from(color_count) > MAX_BOOK_ENTRIES {
        return Err(LibraryError::TooManyEntries);
    }

    let cmyk = CmykToLab::new();
    let component_bytes = color_model.component_bytes();
    let mut entries = Vec::with_capacity(usize::from(color_count));
    for _ in 0..color_count {
        let raw_name = reader.string()?;
        let code = reader.take(6)?;
        let components = reader.take(component_bytes)?;
        if raw_name.is_empty() {
            continue;
        }
        let ink_number = String::from_utf8_lossy(code).trim().to_string();
        let ink_number = if ink_number.is_empty() {
            raw_name.clone()
        } else {
            ink_number
        };
        let value = match color_model {
            BookColorModel::Rgb => {
                let lab = model::srgb_to_lab([components[0], components[1], components[2]]);
                lab.map(|v| v as f32)
            }
            BookColorModel::Lab => {
                let l = f32::from(components[0]) * 100.0 / 255.0;
                let a = f32::from(components[1]) - 128.0;
                let b = f32::from(components[2]) - 128.0;
                [l, a, b]
            }
            BookColorModel::Cmyk => cmyk.lab(components),
        };
        entries.push(SpotEntry {
            ink_number,
            name: format!("{prefix}{raw_name}{suffix}"),
            value,
        });
    }

    let spot = match reader.remaining() {
        0 => SpotKind::Unspecified,
        8 => match reader.take(8)? {
            b"spflspot" => SpotKind::Spot,
            b"spflproc" => SpotKind::Process,
            _ => return Err(LibraryError::TrailingData),
        },
        _ => return Err(LibraryError::TrailingData),
    };

    Ok(SpotBook {
        id,
        name,
        description,
        color_model,
        spot,
        page_size,
        page_key,
        entries,
    })
}

/// The independently authored sample books bundled with the application.
pub fn bundled_books() -> Vec<SpotBook> {
    [STUDIO_BOOK, PRINT_BOOK]
        .into_iter()
        .filter_map(|bytes| decode_acb(bytes).ok())
        .collect()
}

fn resolve_label(raw: &str) -> String {
    let text = if raw.starts_with("$$$/") {
        raw.split_once('=').map_or(raw, |(_, value)| value)
    } else {
        raw
    };
    text.replace("^R", "®")
        .replace("^C", "©")
        .replace("^T", "™")
}

struct CmykToLab {
    transform: Option<SpaceTransform>,
}

impl CmykToLab {
    fn new() -> Self {
        let transform = SpaceTransform::new(
            &Profile::coated_cmyk(),
            &Profile::srgb(),
            Intent::RelativeColorimetric,
            true,
        )
        .ok();
        Self { transform }
    }

    fn lab(&self, components: &[u8]) -> [f32; 3] {
        // ACB stores 255 - ink*2.55: 0 is 100% ink, 255 is 0% ink.
        let inks = [
            255 - components[0],
            255 - components[1],
            255 - components[2],
            255 - components[3],
        ];
        let rgb = if let Some(transform) = &self.transform {
            let mut out = [0u8; 3];
            transform.apply(&inks, &mut out);
            out
        } else {
            naive_cmyk_to_rgb(inks)
        };
        model::srgb_to_lab(rgb).map(|v| v as f32)
    }
}

fn naive_cmyk_to_rgb([c, m, y, k]: [u8; 4]) -> [u8; 3] {
    let k = u16::from(k);
    let channel = |value: u8| {
        let ink = u16::from(value);
        ((255 - ink) * (255 - k) / 255) as u8
    };
    [channel(c), channel(m), channel(y)]
}

struct Reader<'a> {
    bytes: &'a [u8],
    pos: usize,
}

impl<'a> Reader<'a> {
    fn new(bytes: &'a [u8]) -> Self {
        Self { bytes, pos: 0 }
    }

    fn remaining(&self) -> usize {
        self.bytes.len().saturating_sub(self.pos)
    }

    fn take(&mut self, count: usize) -> Result<&'a [u8], LibraryError> {
        if self.remaining() < count {
            return Err(LibraryError::Truncated);
        }
        let out = &self.bytes[self.pos..self.pos + count];
        self.pos += count;
        Ok(out)
    }

    fn u16(&mut self) -> Result<u16, LibraryError> {
        let bytes = self.take(2)?;
        Ok(u16::from_be_bytes([bytes[0], bytes[1]]))
    }

    fn u32(&mut self) -> Result<u32, LibraryError> {
        let bytes = self.take(4)?;
        Ok(u32::from_be_bytes([bytes[0], bytes[1], bytes[2], bytes[3]]))
    }

    fn string(&mut self) -> Result<String, LibraryError> {
        let units = self.u32()? as usize;
        if units > MAX_STRING_UNITS {
            return Err(LibraryError::InvalidString);
        }
        let bytes = self.take(units * 2)?;
        let mut values = Vec::with_capacity(units);
        for pair in bytes.as_chunks::<2>().0 {
            values.push(u16::from_be_bytes(*pair));
        }
        String::from_utf16(&values).map_err(|_| LibraryError::InvalidString)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn string(out: &mut Vec<u8>, value: &str) {
        out.extend_from_slice(&(value.encode_utf16().count() as u32).to_be_bytes());
        for unit in value.encode_utf16() {
            out.extend_from_slice(&unit.to_be_bytes());
        }
    }

    fn book(
        title: &str,
        prefix: &str,
        suffix: &str,
        model: u16,
        records: &[(&str, &str, &[u8])],
        tail: Option<&[u8]>,
    ) -> Vec<u8> {
        let mut out = Vec::new();
        out.extend_from_slice(b"8BCB");
        out.extend_from_slice(&1u16.to_be_bytes());
        out.extend_from_slice(&0x1234u16.to_be_bytes());
        string(&mut out, title);
        string(&mut out, prefix);
        string(&mut out, suffix);
        string(&mut out, "$$$/colorbook/Test/description=Test ^R ^C ^T");
        out.extend_from_slice(&(records.len() as u16).to_be_bytes());
        out.extend_from_slice(&4u16.to_be_bytes());
        out.extend_from_slice(&1u16.to_be_bytes());
        out.extend_from_slice(&model.to_be_bytes());
        for (name, code, components) in records {
            string(&mut out, name);
            out.extend_from_slice(code.as_bytes());
            out.extend_from_slice(components);
        }
        if let Some(tail) = tail {
            out.extend_from_slice(tail);
        }
        out
    }

    #[test]
    fn decodes_lab_book_and_skips_dummy_records() {
        let bytes = book(
            "$$$/colorbook/Test/title=Test Book",
            "$$$/colorbook/Test/prefix=Test ",
            " AdPro",
            7,
            &[
                ("Pink", " 71-1D", &[0xf8, 0x7b, 0x7b]),
                ("", "      ", &[0, 0, 0]),
                ("Blue", " 72-2B", &[0x40, 0x80, 0xc0]),
            ],
            Some(b"spflspot"),
        );
        let decoded = decode_acb(&bytes).unwrap();
        assert_eq!(decoded.id, 0x1234);
        assert_eq!(decoded.name, "Test Book");
        assert_eq!(decoded.description, "Test ® © ™");
        assert_eq!(decoded.color_model, BookColorModel::Lab);
        assert_eq!(decoded.spot, SpotKind::Spot);
        assert_eq!(decoded.page_size, 4);
        assert_eq!(decoded.page_key, 1);
        assert_eq!(decoded.entries.len(), 2);
        assert_eq!(decoded.entries[0].ink_number, "71-1D");
        assert_eq!(decoded.entries[0].name, "Test Pink AdPro");
        assert!((decoded.entries[0].value[0] - 97.2549).abs() < 0.01);
        assert_eq!(
            (decoded.entries[0].value[1], decoded.entries[0].value[2]),
            (-5.0, -5.0)
        );
        assert_eq!(decoded.entries[1].ink_number, "72-2B");
        assert_eq!(decoded.entries[1].name, "Test Blue AdPro");
    }

    #[test]
    fn decodes_rgb_and_cmyk_models() {
        let rgb = book(
            "RGB",
            "",
            "",
            0,
            &[("Red", "R-01  ", &[255, 0, 0])],
            Some(b"spflproc"),
        );
        let decoded = decode_acb(&rgb).unwrap();
        assert_eq!(decoded.color_model, BookColorModel::Rgb);
        assert_eq!(decoded.spot, SpotKind::Process);
        let expected = model::srgb_to_lab([255, 0, 0]).map(|v| v as f32);
        assert_eq!(decoded.entries[0].value, expected);

        let cmyk = book(
            "CMYK",
            "",
            "",
            2,
            &[("Cyan", "C-01  ", &[0, 255, 255, 255])],
            None,
        );
        let decoded = decode_acb(&cmyk).unwrap();
        assert_eq!(decoded.color_model, BookColorModel::Cmyk);
        assert_eq!(decoded.spot, SpotKind::Unspecified);
        let transform = CmykToLab::new();
        assert_eq!(decoded.entries[0].value, transform.lab(&[0, 255, 255, 255]));
        assert!(decoded.entries[0].value[1] < -10.0);
    }

    #[test]
    fn nearest_finds_closest_lab_entry() {
        let decoded = decode_acb(&book(
            "Nearest",
            "",
            "",
            7,
            &[
                ("Red", "A     ", &[0xf8, 0x7b, 0x7b]),
                ("Blue", "B     ", &[0x40, 0x80, 0xc0]),
                ("Green", "C     ", &[0x80, 0x40, 0x80]),
            ],
            None,
        ))
        .unwrap();
        assert_eq!(decoded.nearest_index([30.0, 0.0, 50.0]), Some(1));
        assert_eq!(decoded.nearest([90.0, 0.0, 0.0]).unwrap().ink_number, "A");
        let empty = SpotBook {
            entries: Vec::new(),
            ..decoded
        };
        assert!(empty.nearest([50.0, 0.0, 0.0]).is_none());
    }

    #[test]
    fn malformed_books_fail_safely() {
        assert_eq!(decode_acb(b"nope"), Err(LibraryError::InvalidSignature));
        let mut wrong_version = book("V", "", "", 7, &[], None);
        wrong_version[4..6].copy_from_slice(&2u16.to_be_bytes());
        assert_eq!(
            decode_acb(&wrong_version),
            Err(LibraryError::UnsupportedVersion(2))
        );
        let unsupported = book("M", "", "", 3, &[], None);
        assert_eq!(
            decode_acb(&unsupported),
            Err(LibraryError::UnsupportedColorModel(3))
        );
        let mut truncated = book("T", "", "", 7, &[("One", "1     ", &[1, 2, 3])], None);
        truncated.pop();
        assert_eq!(decode_acb(&truncated), Err(LibraryError::Truncated));
        let trailing = book("X", "", "", 7, &[], Some(b"12345678"));
        assert_eq!(decode_acb(&trailing), Err(LibraryError::TrailingData));
        let mut oversized = vec![0u8; MAX_BOOK_BYTES + 1];
        oversized[..4].copy_from_slice(b"8BCB");
        assert_eq!(decode_acb(&oversized), Err(LibraryError::TooLarge));
    }

    #[test]
    fn bundled_books_decode() {
        let books = bundled_books();
        assert_eq!(books.len(), 2);
        assert_eq!(books[0].name, "Pictura Studio");
        assert_eq!(books[0].spot, SpotKind::Spot);
        assert_eq!(books[0].entries.len(), 12);
        assert_eq!(books[1].name, "Pictura Print");
        assert_eq!(books[1].spot, SpotKind::Process);
        assert_eq!(books[1].entries.len(), 8);
        assert!(books.iter().all(|book| !book.entries.is_empty()));
    }
}
