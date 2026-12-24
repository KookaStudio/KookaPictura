//! Borrow a validated RGB or RGBA store for a pointwise adjustment.

use pictura_core::{BitDepth, PixelBuffer, Sample, Samples};

use crate::common::{map_lut, map_rgb};

type Rgb = [f64; 3];

pub(crate) enum Pixels<'a> {
    Bytes(&'a mut PixelBuffer, usize),
    Native(&'a mut Samples, usize, usize, u8),
}

impl Pixels<'_> {
    pub(crate) fn depth(&self) -> BitDepth {
        match self {
            Self::Bytes(..) => BitDepth::Eight,
            Self::Native(samples, ..) => samples.depth(),
        }
    }

    pub(crate) fn map(self, f: impl Fn(Rgb) -> Rgb + Sync + Send) {
        match self {
            Self::Bytes(buf, n) => map_rgb(buf, n, |r, g, b| {
                f([r, g, b].map(u8::to_unit)).map(u8::from_unit)
            }),
            Self::Native(samples, w, h, channels) => samples.map_color_planes(w, h, channels, f),
        }
    }

    // Some byte kernels round half steps directly on the 0..255 scale.
    // Dividing by 255 before rounding can move a tie by one ulp.
    pub(crate) fn map_255(self, f: impl Fn(Rgb) -> Rgb + Sync + Send) {
        match self {
            Self::Bytes(buf, n) => map_rgb(buf, n, |r, g, b| {
                f([r, g, b].map(f64::from)).map(|v| v.round() as u8)
            }),
            Self::Native(..) => self.map(|rgb| f(rgb.map(|v| v * 255.0)).map(|v| v / 255.0)),
        }
    }

    // Gradient and shadow arithmetic historically uses byte values for
    // PixelBuffer and unit values for Samples, even for Samples::U8.
    pub(crate) fn scale(&self) -> f64 {
        match self {
            Self::Bytes(..) => 255.0,
            Self::Native(..) => 1.0,
        }
    }

    pub(crate) fn map_scaled(self, f: impl Fn(Rgb) -> Rgb + Sync + Send) {
        match self {
            Self::Bytes(..) => self.map_255(f),
            Self::Native(..) => self.map(f),
        }
    }

    pub(crate) fn map_channel(self, f: impl Fn(f64) -> f64 + Sync + Send) {
        match self {
            Self::Bytes(buf, n) => {
                let lut = std::array::from_fn(|i| u8::from_unit(f(i as f64 / 255.0)));
                map_lut(buf, n, &lut);
            }
            Self::Native(..) => self.map(|rgb| rgb.map(&f)),
        }
    }
}
