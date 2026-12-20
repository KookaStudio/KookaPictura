//! High-depth document channel conversions and combine operations.
//!
//! `Selection` stays an 8-bit coverage mask; a 16/32-bit document channel keeps
//! its native `u16`/`f32` samples and crosses this boundary when saved or
//! loaded. `to_channel` / `from_channel` remain the 8-bit working conversions.

use pictura_core::{BitDepth, Samples};

use crate::{SelectError, SelectOp, Selection};

impl Selection {
    /// Widen this 8-bit selection to native channel samples at `depth`: `v * 257`
    /// at 16-bit, `v / 255` at 32-bit, and the bytes unchanged at 8-bit. Returns
    /// `None` for a depth-1 channel.
    pub fn to_channel_samples(&self, depth: BitDepth) -> Option<Samples> {
        match depth {
            BitDepth::One => None,
            BitDepth::Eight => Some(Samples::U8(self.coverage_bytes().into())),
            BitDepth::Sixteen | BitDepth::ThirtyTwo => {
                Some(Samples::widen_from_u8(&self.coverage_bytes(), depth))
            }
        }
    }

    /// Narrow native channel samples to an 8-bit selection using the shared
    /// `Samples::narrow_to_u8` rule. `width`/`height` must match the sample
    /// count.
    pub fn from_channel_samples(
        samples: &Samples,
        width: u32,
        height: u32,
    ) -> Result<Selection, SelectError> {
        let expected = width as usize * height as usize;
        if samples.len() != expected {
            return Err(SelectError::SizeMismatch(format!(
                "channel samples have {} samples, expected {expected} for {width}x{height}",
                samples.len()
            )));
        }
        Ok(Selection {
            width,
            height,
            data: samples.narrow_to_u8().into(),
        })
    }
}

/// Combine the 8-bit `incoming` selection into native channel samples `base`
/// with `op`, preserving `base`'s fractional precision. Intersect rounds at the
/// sample scale: `round(a * b / 255)` for `u8`, `round(a * b / 65535)` for
/// `u16`, and `a * b` in unit space for `f32`.
pub fn combine_native_samples(
    base: &mut Samples,
    incoming: &Selection,
    op: SelectOp,
) -> Result<(), SelectError> {
    let expected = incoming.width as usize * incoming.height as usize;
    if base.len() != expected {
        return Err(SelectError::SizeMismatch(format!(
            "channel samples have {} samples, expected {expected} for {}x{}",
            base.len(),
            incoming.width,
            incoming.height
        )));
    }
    let coverage = incoming.coverage_bytes();
    match base {
        Samples::U8(v) => {
            for (dst, &src) in v.as_mut_slice().iter_mut().zip(&coverage) {
                *dst = match op {
                    SelectOp::Replace => src,
                    SelectOp::Add => (*dst).max(src),
                    SelectOp::Subtract => dst.saturating_sub(src),
                    SelectOp::Intersect => (((u16::from(*dst) * u16::from(src)) + 127) / 255) as u8,
                };
            }
        }
        Samples::U16(v) => {
            for (dst, &src) in v.as_mut_slice().iter_mut().zip(&coverage) {
                let incoming = u16::from(src) * 257;
                *dst = match op {
                    SelectOp::Replace => incoming,
                    SelectOp::Add => (*dst).max(incoming),
                    SelectOp::Subtract => dst.saturating_sub(incoming),
                    SelectOp::Intersect => {
                        (((u32::from(*dst) * u32::from(incoming)) + 32_767) / 65_535) as u16
                    }
                };
            }
        }
        Samples::F32(v) => {
            for (dst, &src) in v.as_mut_slice().iter_mut().zip(&coverage) {
                let incoming = f32::from(src) / 255.0;
                *dst = match op {
                    SelectOp::Replace => incoming,
                    SelectOp::Add => dst.max(incoming),
                    SelectOp::Subtract => (*dst - incoming).max(0.0),
                    SelectOp::Intersect => *dst * incoming,
                };
            }
        }
    }
    Ok(())
}

/// Complement native channel samples in the channel's own domain:
/// `255 - v` for `u8`, `65535 - v` for `u16`, and `1.0 - v` for `f32`.
pub fn complement_native_samples(samples: &mut Samples) {
    match samples {
        Samples::U8(v) => {
            for sample in v.as_mut_slice() {
                *sample = 255 - *sample;
            }
        }
        Samples::U16(v) => {
            for sample in v.as_mut_slice() {
                *sample = u16::MAX - *sample;
            }
        }
        Samples::F32(v) => {
            for sample in v.as_mut_slice() {
                *sample = 1.0 - *sample;
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn selection(value: u8, width: u32, height: u32) -> Selection {
        Selection {
            width,
            height,
            data: vec![value; width as usize * height as usize].into(),
        }
    }

    #[test]
    fn selection_widens_to_native_samples() {
        let sel = selection(64, 2, 1);
        let Samples::U16(samples) = sel.to_channel_samples(BitDepth::Sixteen).unwrap() else {
            panic!("16-bit samples");
        };
        assert_eq!(samples.as_slice(), &[16448, 16448]);
        let Samples::F32(samples) = sel.to_channel_samples(BitDepth::ThirtyTwo).unwrap() else {
            panic!("32-bit samples");
        };
        let expected = 64.0f32 / 255.0;
        assert_eq!(samples.as_slice(), &[expected, expected]);
        assert!(sel.to_channel_samples(BitDepth::One).is_none());
    }

    #[test]
    fn native_samples_narrow_to_selection() {
        let samples = Samples::F32(vec![0.5f32, 0.5].into());
        let sel = Selection::from_channel_samples(&samples, 2, 1).unwrap();
        assert_eq!(sel.data.to_vec(), vec![128, 128]);
        let samples = Samples::U16(vec![0x8001u16, 0x8040].into());
        let sel = Selection::from_channel_samples(&samples, 2, 1).unwrap();
        assert_eq!(sel.data.to_vec(), vec![0x80, 0x80]);
    }

    #[test]
    fn from_channel_samples_rejects_wrong_length() {
        let samples = Samples::U16(vec![0u16; 3].into());
        assert!(Selection::from_channel_samples(&samples, 2, 2).is_err());
    }

    #[test]
    fn selection_round_trips_through_native_samples() {
        let sel = Selection {
            width: 3,
            height: 2,
            data: vec![0, 1, 64, 128, 254, 255].into(),
        };
        for depth in [BitDepth::Sixteen, BitDepth::ThirtyTwo] {
            let samples = sel.to_channel_samples(depth).unwrap();
            let back = Selection::from_channel_samples(&samples, 3, 2).unwrap();
            assert_eq!(back, sel, "{depth:?}");
        }
    }

    #[test]
    fn native_combine_preserves_fractional_coverage() {
        let mut base = Samples::U16(vec![0x8001u16; 4].into());
        combine_native_samples(&mut base, &selection(64, 2, 2), SelectOp::Add).unwrap();
        let Samples::U16(samples) = base else {
            panic!("u16");
        };
        assert_eq!(samples.as_slice(), &[0x8001u16; 4]);

        let mut base = Samples::U16(vec![0x8001u16; 4].into());
        combine_native_samples(&mut base, &selection(64, 2, 2), SelectOp::Subtract).unwrap();
        let Samples::U16(samples) = base else {
            panic!("u16");
        };
        assert_eq!(samples.as_slice(), &[0x3fc1u16; 4]);

        let mut base = Samples::U16(vec![0x8001u16; 4].into());
        combine_native_samples(&mut base, &selection(64, 2, 2), SelectOp::Replace).unwrap();
        let Samples::U16(samples) = base else {
            panic!("u16");
        };
        assert_eq!(samples.as_slice(), &[16448u16; 4]);
    }

    #[test]
    fn native_combine_intersect_is_rounded_product() {
        let mut base = Samples::U16(vec![0x8001u16; 4].into());
        combine_native_samples(&mut base, &selection(128, 2, 2), SelectOp::Intersect).unwrap();
        let Samples::U16(samples) = base else {
            panic!("u16");
        };
        assert_eq!(samples.as_slice(), &[16449u16; 4]);
        assert_ne!(samples[0] % 257, 0, "not quantized to an 8-bit widening");
    }

    #[test]
    fn native_combine_f32_preserves_fraction() {
        let mut base = Samples::F32(vec![0.25f32; 4].into());
        combine_native_samples(&mut base, &selection(128, 2, 2), SelectOp::Add).unwrap();
        let Samples::F32(samples) = base else {
            panic!("f32");
        };
        let widened = 128.0f32 / 255.0;
        assert_eq!(samples.as_slice(), &[widened; 4]);
        let mut base = Samples::F32(samples.to_vec().into());
        combine_native_samples(&mut base, &selection(64, 2, 2), SelectOp::Subtract).unwrap();
        let Samples::F32(samples) = base else {
            panic!("f32");
        };
        let expected = 64.0f32 / 255.0;
        assert_eq!(samples.as_slice(), &[expected; 4]);
    }

    #[test]
    fn complement_native_samples_uses_the_sample_domain() {
        let mut u16s = Samples::U16(vec![0x8001u16, 0, 65535].into());
        complement_native_samples(&mut u16s);
        let Samples::U16(v) = u16s else { panic!("u16") };
        assert_eq!(v.as_slice(), &[0x7ffe, 65535, 0]);
        let mut f32s = Samples::F32(vec![0.9f32, 0.0, 1.0].into());
        complement_native_samples(&mut f32s);
        let Samples::F32(v) = f32s else { panic!("f32") };
        assert!((v[0] - 0.1).abs() < 1e-6);
        assert_eq!(v[1], 1.0);
        assert_eq!(v[2], 0.0);
    }
}
