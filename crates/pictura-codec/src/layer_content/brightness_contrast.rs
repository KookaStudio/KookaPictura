//! Brightness/Contrast blocks (#1871).
//!
//! Photoshop stores a legacy layer in `brit` alone. A normal layer gets a
//! zeroed `brit` plus a `CgEd` descriptor (`Vrsn`, `Brgh`, `Cntr`, `means`,
//! `Lab `, `useLegacy`, `Auto`), which holds the real values. In memory a
//! layer keeps whichever block carries its values. The writer adds the zeroed
//! `brit` in front of a `CgEd` ([`write_blocks`]).

use crate::adjustment_params::fields as loc;
use crate::DescValue;
use pictura_core::{Adjustment, AdjustmentData, BrightnessContrastParams};

use super::basic::desc_item;

/// The mean `brit` records when none is known.
const MEAN: i16 = 127;

fn in_range(p: &BrightnessContrastParams) -> bool {
    let ((b0, b1), (c0, c1)) = BrightnessContrastParams::ranges(p.use_legacy);
    (b0..=b1).contains(&p.brightness) && (c0..=c1).contains(&p.contrast)
}

/// `brit`: brightness (i16), contrast (i16), mean (i16), lab_only (u8), pad.
/// A `brit` with no `CgEd` is a legacy layer. Earlier Pictura builds wrote
/// brightness up to ±150 here; it is clamped to legacy's ±100.
pub fn decode_brit(d: &[u8]) -> Option<Adjustment> {
    let brightness = loc::BRIGHTNESS.read(d)?;
    let contrast = loc::CONTRAST.read(d)?;
    if !(-150..=150).contains(&brightness) || !(-100..=100).contains(&contrast) {
        return None;
    }
    Some(Adjustment::BrightnessContrast(BrightnessContrastParams {
        brightness: brightness.clamp(-100, 100),
        contrast,
        use_legacy: true,
    }))
}

/// `CgEd`: a version-16 descriptor. A missing `useLegacy` is the normal curve.
pub fn decode_cged(d: &[u8]) -> Option<Adjustment> {
    super::adjustment_descriptor(
        b"CgEd",
        super::Descriptor::Raw(d),
        &mut crate::budget::DecodeBudget::unlimited(),
    )
    .ok()
}

pub fn cged_from_desc(obj: &DescValue) -> Option<Adjustment> {
    let long = |key: &[u8]| match desc_item(obj, key) {
        Some(DescValue::Long(n)) => i16::try_from(*n).ok(),
        None => Some(0),
        Some(_) => None,
    };
    let use_legacy = match desc_item(obj, b"useLegacy") {
        Some(DescValue::Bool(b)) => *b,
        None => false,
        Some(_) => return None,
    };
    let params = BrightnessContrastParams {
        brightness: long(loc::BRGH)?,
        contrast: long(loc::CNTR)?,
        use_legacy,
    };
    in_range(&params).then_some(Adjustment::BrightnessContrast(params))
}

fn brit_bytes(brightness: i16, contrast: i16, mean: i16) -> Vec<u8> {
    let mut data = Vec::with_capacity(8);
    data.extend_from_slice(&brightness.to_be_bytes());
    data.extend_from_slice(&contrast.to_be_bytes());
    data.extend_from_slice(&mean.to_be_bytes());
    data.extend_from_slice(&[0, 0]);
    data
}

fn clamp(p: BrightnessContrastParams) -> BrightnessContrastParams {
    let ((b0, b1), (c0, c1)) = BrightnessContrastParams::ranges(p.use_legacy);
    BrightnessContrastParams {
        brightness: p.brightness.clamp(b0, b1),
        contrast: p.contrast.clamp(c0, c1),
        ..p
    }
}

/// A normal-curve layer: the `CgEd` descriptor as Photoshop writes it. Inputs
/// are clamped to −150…150 and −50…100.
pub fn encode_brightness_contrast(brightness: i16, contrast: i16) -> AdjustmentData {
    let p = clamp(BrightnessContrastParams {
        brightness,
        contrast,
        use_legacy: false,
    });
    let long = |key: &[u8], v: i32| (key.to_vec(), DescValue::Long(v));
    let flag = |key: &[u8], v: bool| (key.to_vec(), DescValue::Bool(v));
    let obj = DescValue::Object {
        name: String::new(),
        class_id: b"null".to_vec(),
        items: vec![
            long(b"Vrsn", 1),
            long(b"Brgh", i32::from(p.brightness)),
            long(b"Cntr", i32::from(p.contrast)),
            long(b"means", i32::from(MEAN)),
            flag(b"Lab ", false),
            flag(b"useLegacy", false),
            flag(b"Auto", false),
        ],
    };
    AdjustmentData {
        key: *b"CgEd",
        data: crate::write_descriptor(&obj).into(),
    }
}

/// A legacy layer: `brit` alone, inputs clamped to −100…100.
pub fn encode_brightness_contrast_legacy(brightness: i16, contrast: i16) -> AdjustmentData {
    let p = clamp(BrightnessContrastParams {
        brightness,
        contrast,
        use_legacy: true,
    });
    AdjustmentData {
        key: *b"brit",
        data: brit_bytes(p.brightness, p.contrast, MEAN).into(),
    }
}

/// `p` in its block form: `CgEd` for the normal curve, `brit` for legacy.
pub fn encode_brightness_contrast_params(p: &BrightnessContrastParams) -> AdjustmentData {
    if p.use_legacy {
        encode_brightness_contrast_legacy(p.brightness, p.contrast)
    } else {
        encode_brightness_contrast(p.brightness, p.contrast)
    }
}

/// The tagged blocks a layer's `CgEd` adjustment is saved as: a `brit` first,
/// zeroed for the normal curve or holding the values for a legacy `CgEd`,
/// then the `CgEd` itself. `None` for any other block.
pub(crate) fn write_blocks(adjustment: &AdjustmentData) -> Option<[AdjustmentData; 2]> {
    if adjustment.key != *b"CgEd" {
        return None;
    }
    let brit = match decode_cged(&adjustment.data) {
        Some(Adjustment::BrightnessContrast(p)) if p.use_legacy => {
            brit_bytes(p.brightness, p.contrast, MEAN)
        }
        _ => vec![0; 8],
    };
    Some([
        AdjustmentData {
            key: *b"brit",
            data: brit.into(),
        },
        adjustment.clone(),
    ])
}
