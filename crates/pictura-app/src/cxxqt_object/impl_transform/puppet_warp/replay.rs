//! The Action parameters of a Puppet Warp step: a versioned, app-native JSON
//! object (a Kooka extension; no CS6 oracle exists for Adobe's descriptor).
//! Pin points are fractions of the target's bounds so a step replays on a
//! target of another size; Expansion stays in pixels.

use serde_json::{json, Value};

use core::pin::Pin;

use super::{
    puppet_warp_available, puppet_warp_begin, puppet_warp_commit, puppet_warp_configure, Snapshot,
    Spec, PIN_FIELDS,
};
use crate::cxxqt_object::qobject::PictureView;

const VERSION: u64 = 1;
const MAX_PINS: usize = 32;
const MAX_OPTION: i64 = 2;
const MAX_EXPANSION: i64 = 256;

/// A decoded step: pins packed back to front for `puppet_warp_configure`, in
/// the target's pixel coordinates.
#[derive(Debug, PartialEq)]
pub(super) struct Decoded {
    pub pins: Vec<f64>,
    pub mode: i32,
    pub density: i32,
    pub expansion: i32,
}

pub(super) fn encode(spec: &Spec, (width, height): (u32, u32)) -> Option<Value> {
    if width == 0 || height == 0 {
        return None;
    }
    let (w, h) = (f64::from(width), f64::from(height));
    let pins: Vec<Value> = spec
        .pins
        .iter()
        .map(|pin| {
            json!([
                pin.rest[0] / w,
                pin.rest[1] / h,
                pin.target[0] / w,
                pin.target[1] / h,
                pin.angle,
                pin.ordinal
            ])
        })
        .collect();
    Some(json!({
        "version": VERSION,
        "mode": spec.mode,
        "density": spec.density,
        "expansion": spec.expansion,
        "pins": pins,
    }))
}

fn option(value: &Value, key: &str, max: i64) -> Result<i32, String> {
    value
        .get(key)
        .and_then(Value::as_i64)
        .filter(|v| (0..=max).contains(v))
        .map(|v| v as i32)
        .ok_or_else(|| format!("the recorded {key} is missing or out of range"))
}

fn finite(value: &Value) -> Option<f64> {
    value.as_f64().filter(|v| v.is_finite())
}

pub(super) fn decode(value: &Value, (width, height): (u32, u32)) -> Result<Decoded, String> {
    match value.get("version").and_then(Value::as_u64) {
        Some(VERSION) => {}
        Some(version) => {
            return Err(format!(
                "the recorded Puppet Warp format {version} is newer than this release reads"
            ))
        }
        None => return Err("the recorded Puppet Warp step has no format version".into()),
    }
    let mode = option(value, "mode", MAX_OPTION)?;
    let density = option(value, "density", MAX_OPTION)?;
    let expansion = option(value, "expansion", MAX_EXPANSION)?;
    let pins = value
        .get("pins")
        .and_then(Value::as_array)
        .filter(|pins| !pins.is_empty() && pins.len() <= MAX_PINS)
        .ok_or("the recorded step needs between 1 and 32 pins")?;
    let (w, h) = (f64::from(width), f64::from(height));
    let mut packed = Vec::with_capacity(pins.len() * PIN_FIELDS);
    let mut ordinals = Vec::with_capacity(pins.len());
    for pin in pins {
        let fields = pin
            .as_array()
            .filter(|fields| fields.len() == PIN_FIELDS)
            .ok_or("a recorded pin is malformed")?;
        let points = fields[..4]
            .iter()
            .map(finite)
            .collect::<Option<Vec<_>>>()
            .ok_or("a recorded pin point is not a finite number")?;
        if !points[..2].iter().all(|v| (0.0..=1.0).contains(v)) {
            return Err("a recorded pin lies outside the target".into());
        }
        let angle = match &fields[4] {
            Value::Null => f64::NAN,
            other => finite(other).ok_or("a recorded pin angle is not a finite number")?,
        };
        let ordinal = fields[5]
            .as_u64()
            .and_then(|v| u32::try_from(v).ok())
            .ok_or("a recorded pin ordinal is malformed")?;
        if ordinals.contains(&ordinal) {
            return Err("two recorded pins share an ordinal".into());
        }
        ordinals.push(ordinal);
        packed.extend([
            points[0] * w,
            points[1] * h,
            points[2] * w,
            points[3] * h,
            angle,
            f64::from(ordinal),
        ]);
    }
    Ok(Decoded {
        pins: packed,
        mode,
        density,
        expansion,
    })
}

pub(super) fn apply(mut view: Pin<&mut PictureView>, params: &str) -> String {
    let Ok(value) = serde_json::from_str::<serde_json::Value>(params) else {
        return "the recorded Puppet Warp step is not valid JSON".into();
    };
    if !puppet_warp_available(&view) {
        return "no eligible Puppet Warp target is active".into();
    }
    let mut session = puppet_warp_begin(view.as_mut());
    let Some(size) = session.snapshot.as_ref().map(Snapshot::size) else {
        return "no eligible Puppet Warp target is active".into();
    };
    let decoded = match decode(&value, size) {
        Ok(decoded) => decoded,
        Err(reason) => return reason,
    };
    match puppet_warp_configure(
        &mut session,
        &decoded.pins,
        decoded.mode,
        decoded.density,
        decoded.expansion,
    ) {
        0 => "the recorded pins do not fit the target mesh or its limits".into(),
        1 => "the recorded mesh leaves the target unchanged".into(),
        _ if !puppet_warp_commit(view, &session) => {
            "the target refused the Puppet Warp result".into()
        }
        _ => String::new(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_ops::puppet_warp::Pin;

    fn spec() -> Spec {
        Spec {
            pins: vec![
                Pin {
                    rest: [40.0, 60.0],
                    target: [40.0, 60.0],
                    angle: Some(0.25),
                    ordinal: 3,
                },
                Pin {
                    rest: [110.0, 60.0],
                    target: [125.0, 75.0],
                    angle: None,
                    ordinal: 7,
                },
            ],
            mode: 0,
            density: 2,
            expansion: 4,
        }
    }

    #[test]
    fn replay_encode_is_relative_to_bounds() {
        let value = encode(&spec(), (160, 120)).unwrap();
        assert_eq!(value["version"], 1);
        assert_eq!(
            (&value["mode"], &value["density"], &value["expansion"]),
            (&json!(0), &json!(2), &json!(4))
        );
        assert_eq!(value["pins"][0], json!([0.25, 0.5, 0.25, 0.5, 0.25, 3]));
        assert_eq!(
            value["pins"][1],
            json!([0.6875, 0.5, 0.78125, 0.625, null, 7])
        );
        assert!(encode(&spec(), (0, 120)).is_none());
    }

    #[test]
    fn replay_round_trips_the_spec() {
        let value = encode(&spec(), (160, 120)).unwrap();
        let decoded = decode(&value, (160, 120)).unwrap();
        assert_eq!(
            (decoded.mode, decoded.density, decoded.expansion),
            (0, 2, 4)
        );
        assert_eq!(decoded.pins[..4], [40.0, 60.0, 40.0, 60.0]);
        assert_eq!(decoded.pins[4..6], [0.25, 3.0]);
        assert_eq!(decoded.pins[6..10], [110.0, 60.0, 125.0, 75.0]);
        assert!(decoded.pins[10].is_nan());
        assert_eq!(decoded.pins[11], 7.0);
    }

    #[test]
    fn replay_decode_scales_to_new_bounds() {
        let value = encode(&spec(), (160, 120)).unwrap();
        let decoded = decode(&value, (320, 60)).unwrap();
        assert_eq!(decoded.pins[..4], [80.0, 30.0, 80.0, 30.0]);
        assert_eq!(decoded.pins[6..10], [220.0, 30.0, 250.0, 37.5]);
        assert_eq!(decoded.expansion, 4);
    }

    #[test]
    fn replay_decode_rejects_malformed_payloads() {
        let good = encode(&spec(), (160, 120)).unwrap();
        let with = |edit: &dyn Fn(&mut Value)| {
            let mut value = good.clone();
            edit(&mut value);
            decode(&value, (160, 120)).unwrap_err()
        };
        assert!(with(&|v| v["version"] = json!(2)).contains("newer"));
        assert!(with(&|v| {
            v.as_object_mut().unwrap().remove("version");
        })
        .contains("version"));
        assert!(with(&|v| v["mode"] = json!(3)).contains("mode"));
        assert!(with(&|v| v["density"] = json!(-1)).contains("density"));
        assert!(with(&|v| v["expansion"] = json!(257)).contains("expansion"));
        assert!(with(&|v| v["pins"] = json!([])).contains("pins"));
        assert!(
            with(&|v| v["pins"] = json!(vec![json!([0.5, 0.5, 0.5, 0.5, null, 0]); 33]))
                .contains("pins")
        );
        assert!(with(&|v| v["pins"][0] = json!([0.5, 0.5, 0.5])).contains("malformed"));
        assert!(with(&|v| v["pins"][0][2] = json!("x")).contains("finite"));
        assert!(with(&|v| v["pins"][0][0] = json!(1.5)).contains("outside"));
        assert!(with(&|v| v["pins"][0][4] = json!("auto")).contains("angle"));
        assert!(with(&|v| v["pins"][0][5] = json!(-1)).contains("ordinal"));
        assert!(with(&|v| v["pins"][1][5] = json!(3)).contains("share"));
        assert!(decode(&json!("nope"), (160, 120)).is_err());
    }
}
