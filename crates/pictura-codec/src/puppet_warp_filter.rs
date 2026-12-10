//! The Pictura-only Puppet Warp Smart Filter record.
//!
//! A Puppet Warp on a Smart Object is non-destructive: the embedded source
//! stays intact and this record holds the pins and mesh options the compositor
//! re-solves. The `filterID`, class id, and keys are ours, so a document
//! authored here re-opens here and no cross-app interop is claimed.

use crate::descriptor::{get_object_item, DescValue};
use crate::{read_descriptor, write_descriptor};

/// The PSD smart-filter id of a Puppet Warp record (Pictura-only).
pub const PUPPET_WARP_FILTER_ID: i32 = 0x5054_5057; // "PTPW"
/// The entry name a Puppet Warp Smart Filter carries.
pub const PUPPET_WARP_FILTER_NAME: &str = "Puppet Warp";

const VERSION: i32 = 1;
const MAX_PINS: usize = 32;

/// One pin stored by the filter. `angle` is `None` for Auto rotation.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct PuppetWarpPin {
    pub rest: [f64; 2],
    pub target: [f64; 2],
    pub angle: Option<f64>,
    pub ordinal: u32,
}

/// The pins and mesh options of a Puppet Warp Smart Filter, with the source
/// size the pins were authored against so a later placement can rescale them.
#[derive(Clone, Debug, PartialEq)]
pub struct PuppetWarpFilter {
    pub pins: Vec<PuppetWarpPin>,
    pub mode: i32,
    pub density: i32,
    pub expansion: i32,
    pub source: [u32; 2],
}

fn long(items: &[(Vec<u8>, DescValue)], key: &[u8]) -> Option<i32> {
    match get_object_item(items, key) {
        Some(DescValue::Long(value)) => Some(*value),
        _ => None,
    }
}

fn pin_values(pin: &PuppetWarpPin) -> DescValue {
    DescValue::List(vec![
        DescValue::Double(pin.rest[0]),
        DescValue::Double(pin.rest[1]),
        DescValue::Double(pin.target[0]),
        DescValue::Double(pin.target[1]),
        DescValue::Double(pin.angle.unwrap_or(f64::NAN)),
        DescValue::Double(f64::from(pin.ordinal)),
    ])
}

/// Encode the filter's options as a version-16 descriptor block.
pub fn encode_puppet_warp_filter(filter: &PuppetWarpFilter) -> Vec<u8> {
    let pins = DescValue::List(filter.pins.iter().map(pin_values).collect());
    write_descriptor(&DescValue::Object {
        name: String::new(),
        class_id: b"Pictura Puppet Warp".to_vec(),
        items: vec![
            (b"Vrsn".to_vec(), DescValue::Long(VERSION)),
            (b"Mode".to_vec(), DescValue::Long(filter.mode)),
            (b"Dnst".to_vec(), DescValue::Long(filter.density)),
            (b"Expn".to_vec(), DescValue::Long(filter.expansion)),
            (b"SrcW".to_vec(), DescValue::Long(filter.source[0] as i32)),
            (b"SrcH".to_vec(), DescValue::Long(filter.source[1] as i32)),
            (b"Pins".to_vec(), pins),
        ],
    })
}

/// Decode the options of a Puppet Warp record, or `None` for a malformed,
/// wrong-version, oversized, or non-finite record.
pub fn decode_puppet_warp_filter(options: &[u8]) -> Option<PuppetWarpFilter> {
    let DescValue::Object { items, .. } = read_descriptor(options).ok()? else {
        return None;
    };
    if long(&items, b"Vrsn") != Some(VERSION) {
        return None;
    }
    let mode = long(&items, b"Mode")?;
    let density = long(&items, b"Dnst")?;
    let expansion = long(&items, b"Expn")?;
    let width = long(&items, b"SrcW")?;
    let height = long(&items, b"SrcH")?;
    let source = [u32::try_from(width).ok()?, u32::try_from(height).ok()?];
    if source[0] == 0 || source[1] == 0 {
        return None;
    }
    let Some(DescValue::List(pins)) = get_object_item(&items, b"Pins") else {
        return None;
    };
    if pins.len() > MAX_PINS {
        return None;
    }
    let pins = pins
        .iter()
        .map(|entry| {
            let DescValue::List(values) = entry else {
                return None;
            };
            let mut doubles = values.iter().map(|value| match value {
                DescValue::Double(value) => Some(*value),
                _ => None,
            });
            let rest = [doubles.next()??, doubles.next()??];
            let target = [doubles.next()??, doubles.next()??];
            let angle = doubles.next()??;
            let ordinal = doubles.next()??;
            if !rest.iter().chain(&target).all(|v| v.is_finite())
                || ordinal < 0.0
                || ordinal > f64::from(u32::MAX)
                || ordinal.fract() != 0.0
            {
                return None;
            }
            Some(PuppetWarpPin {
                rest,
                target,
                angle: angle.is_finite().then_some(angle),
                ordinal: ordinal as u32,
            })
        })
        .collect::<Option<Vec<_>>>()?;
    Some(PuppetWarpFilter {
        pins,
        mode,
        density,
        expansion,
        source,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn sample() -> PuppetWarpFilter {
        PuppetWarpFilter {
            pins: vec![
                PuppetWarpPin {
                    rest: [1.0, 2.0],
                    target: [3.0, 4.0],
                    angle: None,
                    ordinal: 0,
                },
                PuppetWarpPin {
                    rest: [5.0, 6.0],
                    target: [7.0, 8.0],
                    angle: Some(0.5),
                    ordinal: 1,
                },
            ],
            mode: 1,
            density: 2,
            expansion: 2,
            source: [160, 120],
        }
    }

    #[test]
    fn round_trip_preserves_pins_and_options() {
        let filter = sample();
        let bytes = encode_puppet_warp_filter(&filter);
        assert_eq!(decode_puppet_warp_filter(&bytes), Some(filter));
    }

    #[test]
    fn malformed_or_oversized_records_are_refused() {
        assert!(decode_puppet_warp_filter(&[]).is_none());
        let mut filter = sample();
        filter.source = [0, 120];
        let bytes = encode_puppet_warp_filter(&filter);
        assert!(decode_puppet_warp_filter(&bytes).is_none());
        let mut filter = sample();
        filter.pins = (0..33)
            .map(|ordinal| PuppetWarpPin {
                rest: [0.0, 0.0],
                target: [1.0, 1.0],
                angle: None,
                ordinal,
            })
            .collect();
        let bytes = encode_puppet_warp_filter(&filter);
        assert!(decode_puppet_warp_filter(&bytes).is_none());
    }
}
