//! Shared spot-color book registry and `.acb` import verbs for the picker.

use super::ffi::{ColorBookEntry, ColorBookLoadResult, ColorBookRow};
use cxx_qt_lib::QString;
use pictura_color::library::{bundled_books, decode_acb, SpotBook, SpotKind};
use std::sync::{OnceLock, RwLock};

fn registry() -> &'static RwLock<Vec<SpotBook>> {
    static BOOKS: OnceLock<RwLock<Vec<SpotBook>>> = OnceLock::new();
    BOOKS.get_or_init(|| RwLock::new(bundled_books()))
}

fn packed(rgb: [u8; 3]) -> u32 {
    (u32::from(rgb[0]) << 16) | (u32::from(rgb[1]) << 8) | u32::from(rgb[2])
}

pub fn color_books() -> Vec<ColorBookRow> {
    let Ok(books) = registry().read() else {
        return Vec::new();
    };
    books
        .iter()
        .map(|book| ColorBookRow {
            id: i32::from(book.id),
            name: QString::from(book.name.as_str()),
            description: QString::from(book.description.as_str()),
            entry_count: book.entries.len() as i32,
            spot: book.spot == SpotKind::Spot,
        })
        .collect()
}

pub fn color_book_entries(index: i32) -> Vec<ColorBookEntry> {
    let Ok(index) = usize::try_from(index) else {
        return Vec::new();
    };
    let Ok(books) = registry().read() else {
        return Vec::new();
    };
    let Some(book) = books.get(index) else {
        return Vec::new();
    };
    book.entries
        .iter()
        .map(|entry| {
            let rgb = pictura_color::model::lab_to_srgb(entry.value.map(f64::from));
            ColorBookEntry {
                ink_number: QString::from(entry.ink_number.as_str()),
                name: QString::from(entry.name.as_str()),
                rgb: packed(rgb),
            }
        })
        .collect()
}

pub fn color_book_nearest(index: i32, r: i32, g: i32, b: i32) -> i32 {
    let Ok(index) = usize::try_from(index) else {
        return -1;
    };
    let Ok(books) = registry().read() else {
        return -1;
    };
    let Some(book) = books.get(index) else {
        return -1;
    };
    let rgb = [
        r.clamp(0, 255) as u8,
        g.clamp(0, 255) as u8,
        b.clamp(0, 255) as u8,
    ];
    let lab = pictura_color::model::srgb_to_lab(rgb).map(|value| value as f32);
    book.nearest_index(lab).map_or(-1, |nearest| nearest as i32)
}

pub fn color_book_load(path: &QString) -> ColorBookLoadResult {
    let path = path.to_string();
    let bytes = match std::fs::read(&path) {
        Ok(bytes) => bytes,
        Err(error) => {
            return ColorBookLoadResult {
                index: -1,
                error: QString::from(format!("Could not read {path}: {error}").as_str()),
            };
        }
    };
    let mut book = match decode_acb(&bytes) {
        Ok(book) => book,
        Err(error) => {
            return ColorBookLoadResult {
                index: -1,
                error: QString::from(format!("{path}: {error}").as_str()),
            };
        }
    };
    if book.name.trim().is_empty() {
        book.name = std::path::Path::new(&path)
            .file_stem()
            .and_then(|stem| stem.to_str())
            .unwrap_or("Color Book")
            .to_string();
    }
    let Ok(mut books) = registry().write() else {
        return ColorBookLoadResult {
            index: -1,
            error: QString::from("Color book registry is unavailable"),
        };
    };
    let index = if let Some(existing) = books.iter().position(|item| item.name == book.name) {
        books[existing] = book;
        existing
    } else {
        books.push(book);
        books.len() - 1
    };
    ColorBookLoadResult {
        index: index as i32,
        error: QString::default(),
    }
}

pub fn color_book_clear_for_test() {
    if let Ok(mut books) = registry().write() {
        books.clear();
    }
}

pub fn color_book_restore_for_test() {
    if let Ok(mut books) = registry().write() {
        *books = bundled_books();
    }
}
