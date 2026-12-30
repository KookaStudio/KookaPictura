//! Binary slots and descriptor keys shared by readers and parameter patches.
//! Decoders use these directly without allocating control metadata.

use crate::layer_content::basic::{be_f32, be_i16, be_u16, be_u32};

macro_rules! slot {
    ($name:ident, $ty:ty, $read:ident) => {
        #[derive(Clone, Copy, Debug)]
        pub(crate) struct $name(pub usize);
        impl $name {
            pub(crate) fn read(self, data: &[u8]) -> Option<$ty> {
                $read(data, self.0)
            }
        }
    };
}

slot!(Signed, i16, be_i16);
slot!(Word, u16, be_u16);
slot!(Dword, u32, be_u32);
slot!(Real, f32, be_f32);

pub(crate) const POSTERIZE_LEVELS: Word = Word(0);
pub(crate) const THRESHOLD_LEVEL: Word = Word(0);
pub(crate) const CLARITY: Signed = Signed(2);
pub(crate) const DEHAZE: Signed = Signed(4);

pub(crate) const BRIGHTNESS: Signed = Signed(0);
pub(crate) const CONTRAST: Signed = Signed(2);
pub(crate) const BRGH: &[u8] = b"Brgh";
pub(crate) const CNTR: &[u8] = b"Cntr";
pub(crate) const VIBRANCE: &[u8] = b"vibrance";
pub(crate) const SATURATION: &[u8] = b"Strt";
pub(crate) const TINT: &[u8] = b"useTint";
pub(crate) const TINT_COLOR: &[u8] = b"tintColor";
pub(crate) const BW: [(&[u8], f64); 6] = [
    (b"Rd  ", 40.0),
    (b"Yllw", 60.0),
    (b"Grn ", 40.0),
    (b"Cyn ", 60.0),
    (b"Bl  ", 20.0),
    (b"Mgnt", 80.0),
];

pub(crate) fn levels_start(index: usize) -> usize {
    2 + 10 * index
}
pub(crate) fn levels(index: usize) -> [Word; 5] {
    let at = levels_start(index);
    std::array::from_fn(|i| Word(at + 2 * i))
}

pub(crate) const COLORIZE_FLAG: usize = 2;
pub(crate) const COLORIZE_MARKER: usize = 3;
pub(crate) const COLORIZE: [Signed; 3] = [Signed(4), Signed(6), Signed(8)];
pub(crate) fn hue_range(index: usize) -> usize {
    16 + 14 * index
}
pub(crate) fn hue_settings(group: usize) -> [Signed; 3] {
    let at = if group == 0 {
        10
    } else {
        hue_range(group - 1) + 8
    };
    [Signed(at), Signed(at + 2), Signed(at + 4)]
}
pub(crate) fn floats(index: usize) -> Real {
    Real(2 + 4 * index)
}
pub(crate) const PHOTO_RGB: [Word; 3] = [Word(4), Word(6), Word(8)];
pub(crate) fn photo_filter(xyz: bool) -> (Dword, usize) {
    let density = if xyz { 14 } else { 12 };
    (Dword(density), density + 4)
}
pub(crate) const SHADOW_AMOUNT: Word = Word(0);
pub(crate) const HIGHLIGHT_AMOUNT: Word = Word(2);
pub(crate) const SHADOW_WIDTH: Word = Word(6);
pub(crate) const SHADOW_RADIUS: Word = Word(8);
pub(crate) const HIGHLIGHT_WIDTH: Word = Word(10);
pub(crate) const HIGHLIGHT_RADIUS: Word = Word(12);
pub(crate) const LOCAL_BRIGHTNESS: Signed = Signed(14);
pub(crate) const COLOR_CORRECTION: Signed = Signed(16);
pub(crate) const MIDTONE_CONTRAST: Signed = Signed(18);
pub(crate) const BLACK_CLIP: Word = Word(20);
pub(crate) const WHITE_CLIP: Word = Word(22);

pub(crate) fn balance(tone: usize, component: usize) -> Signed {
    Signed((tone * 3 + component) * 2)
}
pub(crate) const PRESERVE: usize = 18;
pub(crate) const MONOCHROME: Word = Word(2);
pub(crate) fn mixer(output: usize, source: usize) -> Signed {
    Signed(4 + output * 10 + source * 2)
}
pub(crate) const METHOD: Word = Word(2);
pub(crate) fn selective(range: usize, ink: usize) -> Signed {
    Signed(12 + range * 8 + ink * 2)
}
