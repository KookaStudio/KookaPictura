//! Serializable output settings and format-independent processing rules.

use serde::{Deserialize, Serialize};

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct ResizeBounds {
    pub width: u32,
    pub height: u32,
}

#[derive(Clone, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct OutputSettings {
    pub enabled: bool,
    pub resize: Option<ResizeBounds>,
}

#[derive(Clone, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct ImageProcessorSettings {
    pub jpeg: OutputSettings,
    pub psd: OutputSettings,
    pub tiff: OutputSettings,
    pub quality: u8,
    pub convert_srgb: bool,
    pub maximize_compatibility: bool,
    pub tiff_lzw: bool,
    pub copyright: String,
    pub include_icc: bool,
}

impl ImageProcessorSettings {
    pub fn validate(&self) -> Result<(), &'static str> {
        if !self.jpeg.enabled && !self.psd.enabled && !self.tiff.enabled {
            return Err("Select at least one output format");
        }
        if self.jpeg.enabled && jpeg_quality(self.quality).is_none() {
            return Err("JPEG quality must be between 0 and 12");
        }
        for output in [&self.jpeg, &self.psd, &self.tiff] {
            if output.enabled
                && output
                    .resize
                    .is_some_and(|size| size.width == 0 || size.height == 0)
            {
                return Err("Resize bounds must be positive");
            }
        }
        Ok(())
    }
}

pub fn jpeg_quality(quality: u8) -> Option<u8> {
    const VALUES: [u8; 13] = [60, 64, 68, 72, 75, 78, 81, 84, 86, 89, 92, 95, 98];
    VALUES.get(usize::from(quality)).copied()
}

/// Fit within the bounds without enlarging, rounding to the nearest pixel.
pub fn fit_dimensions(width: u32, height: u32, bounds: ResizeBounds) -> Option<(u32, u32)> {
    if width == 0 || height == 0 || bounds.width == 0 || bounds.height == 0 {
        return None;
    }
    if width <= bounds.width && height <= bounds.height {
        return Some((width, height));
    }
    let (numerator, denominator) = if u64::from(bounds.width) * u64::from(height)
        <= u64::from(bounds.height) * u64::from(width)
    {
        (bounds.width, width)
    } else {
        (bounds.height, height)
    };
    let round = |value: u32| {
        ((u64::from(value) * u64::from(numerator) + u64::from(denominator) / 2)
            / u64::from(denominator))
        .max(1) as u32
    };
    Some((round(width), round(height)))
}
