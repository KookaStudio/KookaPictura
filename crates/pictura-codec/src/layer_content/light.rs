//! `PkLt`, the Light adjustment block (#1517): a big-endian `u16` version (1),
//! then six big-endian `f32` values in control order (Exposure, Contrast,
//! Highlights, Shadows, Whites, Blacks), 26 bytes.
//!
//! ponytail: the key and layout are project-owned. Adobe's own key for the CC
//! Light layer is unknown without a CC-saved file, so Photoshop does not read
//! this block; the file's composite still shows the adjustment.

use crate::adjustment_params::fields as loc;
use pictura_core::{Adjustment, AdjustmentData, LightParams};

use super::basic::be_u16;

const VERSION: u16 = 1;
const LEN: usize = 2 + 6 * 4;

pub fn encode_light(p: &LightParams) -> AdjustmentData {
    let mut data = VERSION.to_be_bytes().to_vec();
    for v in p.values() {
        data.extend_from_slice(&(v as f32).to_be_bytes());
    }
    AdjustmentData {
        key: *b"PkLt",
        data: data.into(),
    }
}

/// The Light block, or `None` for another version, a wrong length, or a
/// non-finite or out-of-range value.
pub fn decode_light(d: &[u8]) -> Option<Adjustment> {
    if d.len() != LEN || be_u16(d, 0)? != VERSION {
        return None;
    }
    let mut v = [0.0; 6];
    for (i, slot) in v.iter_mut().enumerate() {
        let x = loc::floats(i).read(d)? as f64;
        let limit = if i == 0 { 5.0 } else { 100.0 };
        if !x.is_finite() || x.abs() > limit {
            return None;
        }
        *slot = x;
    }
    Some(Adjustment::Light(LightParams::from_values(v)))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn light_block_encodes_and_decodes() {
        let p = LightParams {
            exposure: 1.25,
            contrast: -30.0,
            highlights: 45.0,
            shadows: -12.0,
            whites: 7.0,
            blacks: -100.0,
        };
        let block = encode_light(&p);
        assert_eq!(block.key, *b"PkLt");
        assert_eq!(block.data.len(), LEN);
        assert_eq!(decode_light(&block.data), Some(Adjustment::Light(p)));
    }

    #[test]
    fn light_block_refuses_bad_payloads() {
        let good = encode_light(&LightParams::default()).data.to_vec();
        let mut version = good.clone();
        version[1] = 2;
        assert_eq!(decode_light(&version), None);
        assert_eq!(decode_light(&good[..LEN - 1]), None);
        let mut long = good.clone();
        long.push(0);
        assert_eq!(decode_light(&long), None);
        let mut range = good;
        range[2..6].copy_from_slice(&6.0f32.to_be_bytes());
        assert_eq!(decode_light(&range), None);
    }
}
