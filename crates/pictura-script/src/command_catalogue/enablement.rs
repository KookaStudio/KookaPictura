//! The menu enablement matrix: what each catalogue command needs from the
//! active document before its menu item is enabled. The registry ANDs a row
//! with the command's own enablement provider, which keeps the state a row
//! cannot express (undo depth, clipboard contents, the active layer's kind).

mod rows;

use std::collections::HashMap;
use std::sync::OnceLock;

/// Colour modes, one bit each.
pub mod mode {
    pub const BITMAP: u8 = 1 << 0;
    pub const GRAYSCALE: u8 = 1 << 1;
    pub const DUOTONE: u8 = 1 << 2;
    pub const INDEXED: u8 = 1 << 3;
    pub const RGB: u8 = 1 << 4;
    pub const CMYK: u8 = 1 << 5;
    pub const LAB: u8 = 1 << 6;
    pub const MULTICHANNEL: u8 = 1 << 7;
    pub const ALL: u8 = 0xff;
}

/// Bits per channel, one bit each.
pub mod depth {
    pub const ONE: u8 = 1 << 0;
    pub const EIGHT: u8 = 1 << 1;
    pub const SIXTEEN: u8 = 1 << 2;
    pub const THIRTY_TWO: u8 = 1 << 3;
    pub const ALL: u8 = ONE | EIGHT | SIXTEEN | THIRTY_TWO;
}

/// Where a row's rule comes from.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Source {
    /// The CS6 Help states it.
    Help,
    /// What the engine can execute; the CS6 per-item matrix is unsourced.
    Approximated,
}

/// One command's enablement row. `modes`, `depths`, `selection` and
/// `min_layers` apply only when `document` is set; a mode or depth set that
/// admits everything is not checked, so a tab still loading its document
/// passes it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Requires {
    pub document: bool,
    pub modes: u8,
    pub depths: u8,
    pub selection: bool,
    pub min_layers: u8,
    pub source: Source,
}

/// The active document as the matrix reads it, in the same bits. `document`
/// is an open document tab, loaded or not; a loading tab has no mode or depth
/// yet (0).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DocumentState {
    pub document: bool,
    pub mode: u8,
    pub depth: u8,
    pub selection: bool,
    pub layers: u32,
}

/// The row of a command that works without a document.
pub const NONE: Requires = Requires {
    document: false,
    modes: mode::ALL,
    depths: depth::ALL,
    selection: false,
    min_layers: 0,
    source: Source::Approximated,
};

impl Requires {
    pub fn satisfied_by(&self, state: &DocumentState) -> bool {
        !self.document
            || (state.document
                && (self.modes == mode::ALL || self.modes & state.mode != 0)
                && (self.depths == depth::ALL || self.depths & state.depth != 0)
                && (!self.selection || state.selection)
                && state.layers >= u32::from(self.min_layers))
    }
}

/// The row for `id`, or `None` for an id the catalogue does not list.
pub fn requires(id: &str) -> Option<Requires> {
    static INDEX: OnceLock<HashMap<&'static str, Requires>> = OnceLock::new();
    INDEX
        .get_or_init(|| rows::ROWS.iter().copied().collect())
        .get(id)
        .copied()
}

/// The bit for a mode name as `image_mode` reports it; 0 for none.
pub fn mode_bit(name: &str) -> u8 {
    match name {
        "bitmap" => mode::BITMAP,
        "grayscale" => mode::GRAYSCALE,
        "duotone" => mode::DUOTONE,
        "indexed" => mode::INDEXED,
        "rgb" => mode::RGB,
        "cmyk" => mode::CMYK,
        "lab" => mode::LAB,
        "multichannel" => mode::MULTICHANNEL,
        _ => 0,
    }
}

/// The bit for a bits-per-channel count; 0 for none.
pub fn depth_bit(bits: i32) -> u8 {
    match bits {
        1 => depth::ONE,
        8 => depth::EIGHT,
        16 => depth::SIXTEEN,
        32 => depth::THIRTY_TWO,
        _ => 0,
    }
}

#[cfg(test)]
mod tests;
