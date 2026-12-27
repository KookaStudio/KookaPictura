use super::imp::setup;
use super::PictureView;
use crate::cxxqt_object::state::PictureViewRust;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use pictura_color::{GamutCheck, Profile};

#[derive(Clone, Copy, PartialEq, Eq)]
pub(in crate::cxxqt_object) struct GamutWarning {
    on: bool,
    pub(in crate::cxxqt_object) patterns: bool,
    rgb: [u8; 3],
    opacity: u8,
}

impl Default for GamutWarning {
    fn default() -> Self {
        Self {
            on: false,
            patterns: false,
            rgb: [128; 3],
            opacity: 100,
        }
    }
}

pub(super) fn set_gamut_warning(
    mut view: Pin<&mut PictureView>,
    on: bool,
    rgb: u32,
    opacity: u8,
    patterns: bool,
) {
    let [_, r, g, b] = rgb.to_be_bytes();
    let warning = GamutWarning {
        on,
        patterns,
        rgb: [r, g, b],
        opacity: opacity.min(100),
    };
    let mut rust = view.as_mut().rust_mut();
    if rust.proofing.warning() != warning {
        rust.proofing.set_warning(warning);
        rust.canvas_revision = rust.canvas_revision.wrapping_add(1);
    }
}

impl PictureViewRust {
    pub(in crate::cxxqt_object) fn canvas_gamut_mask(&self, data: &[u8]) -> Option<Vec<bool>> {
        if !self.proofing.warning().on
            || self.proofing.warning().opacity == 0
            || !data.len().is_multiple_of(4)
        {
            return None;
        }
        let check = self
            .proofing
            .gamut_check()
            .get_or_init(|| GamutCheck::new(&Profile::srgb(), &setup(&self.proofing.setup())).ok())
            .as_ref()?;
        let straight: Vec<u8> = data
            .as_chunks::<4>()
            .0
            .iter()
            .flat_map(|&[r, g, b, alpha]| {
                [r, g, b].map(|sample| {
                    let alpha = u32::from(alpha).max(1);
                    ((u32::from(sample) * 255 + alpha / 2) / alpha).min(255) as u8
                })
            })
            .collect();
        check.mask(&straight).ok()
    }
}

impl GamutWarning {
    pub(in crate::cxxqt_object) fn apply(
        self,
        data: &mut [u8],
        mask: &[bool],
        width: usize,
        origin: (i32, i32),
    ) {
        let opacity = u32::from(self.opacity);
        for (i, (pixel, &outside)) in data.as_chunks_mut::<4>().0.iter_mut().zip(mask).enumerate() {
            if outside && pixel[3] != 0 {
                let alpha = u32::from(pixel[3]);
                let ink = if self.patterns {
                    let x = i % width + origin.0.rem_euclid(8) as usize;
                    let y = i / width + origin.1.rem_euclid(8) as usize;
                    match (x + y) % 8 {
                        0 | 1 => [0; 3],
                        2 | 3 => [255; 3],
                        _ => self.rgb,
                    }
                } else {
                    self.rgb
                };
                for (channel, rgb) in pixel[..3].iter_mut().zip(ink) {
                    let original = u32::from(*channel) * (100 - opacity) * 255;
                    let warning = u32::from(rgb) * alpha * opacity;
                    *channel = ((original + warning + 12_750) / 25_500) as u8;
                }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn warning_pattern_preserves_transparency_and_crop_phase() {
        let warning = GamutWarning {
            on: true,
            patterns: true,
            ..Default::default()
        };
        let mut row = [127; 16];
        row[12..].fill(0);
        warning.apply(&mut row, &[true, true, false, true], 4, (1, 0));
        assert_eq!(row[..4], [0, 0, 0, 127]);
        assert_eq!(row[4..8], [127; 4]);
        assert_eq!(row[8..12], [127; 4]);
        assert_eq!(row[12..], [0; 4]);
        let mut tile = [127; 4];
        warning.apply(&mut tile, &[true], 1, (2, 0));
        assert_eq!(tile, row[4..8]);
    }
}
