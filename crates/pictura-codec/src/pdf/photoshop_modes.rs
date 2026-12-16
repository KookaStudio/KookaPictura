//! The composite colour spaces of Photoshop's editing data for Indexed and
//! Duotone documents, as Photoshop CC 2015 writes them (OpenSpec change
//! `photoshop-pdf-remaining-editing-data`, design D5 and D6).

use super::object::{Body, Dict, Obj, Objects};
use super::photoshop::resource;
use crate::duotone::{DuotoneInk, DuotoneSpec};
use crate::image_resources::ChannelDisplayInfo;

/// The PSD Transparency Index resource.
const TRANSPARENCY_INDEX: u16 = 1047;

/// `/TransparentIndex`: the document's transparency index, else 255, the value
/// Photoshop wrote for an Indexed document without one.
pub(super) fn transparent_index(resources: &[u8]) -> i64 {
    resource(resources, TRANSPARENCY_INDEX)
        .and_then(|data| data.get(..2))
        .map_or(255, |d| i64::from(u16::from_be_bytes([d[0], d[1]])))
}

/// `[/Indexed base 255 lookup]`, the PSD's plane-major palette interleaved.
pub(super) fn indexed_space(
    objects: &mut Objects,
    owned: &mut Vec<u32>,
    base: Obj,
    palette: &[u8],
) -> Obj {
    let lookup: Vec<u8> = (0..256)
        .flat_map(|i| [palette[i], palette[256 + i], palette[512 + i]])
        .collect();
    let stream = objects.add(Body::Stream(Dict::new(), lookup));
    owned.push(stream);
    Obj::Array(vec![
        Obj::name("Indexed"),
        base,
        Obj::Int(255),
        Obj::Ref(stream),
    ])
}

/// The transfer-curve inputs, in percent, of the thirteen points.
const CURVE_X: [f64; 13] = [
    0.0, 5.0, 10.0, 20.0, 30.0, 40.0, 50.0, 60.0, 70.0, 80.0, 90.0, 95.0, 100.0,
];

/// An ink's transfer curve at `t` in 0..=1: linear between the set points,
/// with 0% → 0% and 100% → 100% where the ends are unset.
fn transfer(curve: &[i16; 13], t: f64) -> f64 {
    let mut points: Vec<(f64, f64)> = curve
        .iter()
        .zip(CURVE_X)
        .filter(|(v, _)| **v >= 0)
        .map(|(v, x)| (x / 100.0, f64::from(*v) / 1000.0))
        .collect();
    if points.first().is_none_or(|p| p.0 > 0.0) {
        points.insert(0, (0.0, 0.0));
    }
    if points.last().is_none_or(|p| p.0 < 1.0) {
        points.push((1.0, 1.0));
    }
    let t = t.clamp(0.0, 1.0);
    for pair in points.windows(2) {
        let ((x0, y0), (x1, y1)) = (pair[0], pair[1]);
        if t <= x1 {
            let y = if x1 > x0 {
                y0 + (y1 - y0) * (t - x0) / (x1 - x0)
            } else {
                y1
            };
            return y.clamp(0.0, 1.0);
        }
    }
    t
}

/// An ink's display colour in 0..=1, as the channel preview shows it.
fn ink_rgb(ink: &DuotoneInk) -> [f64; 3] {
    let info = ChannelDisplayInfo {
        color_space: ink.color.space,
        components: ink.color.components,
        ..ChannelDisplayInfo::default()
    };
    crate::multichannel::preview_rgb(&info).map(|c| f64::from(c) / 255.0)
}

fn byte(v: f64) -> u8 {
    (v.clamp(0.0, 1.0) * 255.0).round() as u8
}

/// Per gray level, Photoshop's layout: each ink's amount after its transfer
/// curve, then an RGB preview in the three `None` slots. PSD gray 0 is full
/// ink.
///
/// `dot_gain` (ink amount → shown ink amount) shapes only the preview slots;
/// the ink amounts are written unchanged.
///
/// ponytail: approximate. Adobe's duotone rendering is unpublished; the
/// preview multiplies the inks as filters, and colour-book inks preview as
/// black (the preview colour has no book).
pub(super) fn duotone_lookup(spec: &DuotoneSpec, dot_gain: Option<&[u8; 256]>) -> Vec<u8> {
    let rgbs: Vec<[f64; 3]> = spec.inks.iter().map(ink_rgb).collect();
    let mut out = Vec::with_capacity(256 * (spec.inks.len() + 3));
    for g in 0..256 {
        let t = 1.0 - f64::from(g) / 255.0;
        let mut preview = [1.0; 3];
        for (ink, rgb) in spec.inks.iter().zip(&rgbs) {
            let amount = transfer(&ink.transfer, t);
            out.push(byte(amount));
            let shown = match dot_gain {
                Some(lut) => f64::from(lut[usize::from(byte(amount))]) / 255.0,
                None => amount,
            };
            for (p, c) in preview.iter_mut().zip(rgb) {
                *p *= 1.0 - shown * (1.0 - c);
            }
        }
        out.extend(preview.map(byte));
    }
    out
}

/// `[/Indexed [/DeviceN inks+None×3 /DeviceRGB tint colorants] 255 lookup]`:
/// the tint transform keeps the three `None` slots, the RGB preview.
pub(super) fn duotone_space(
    objects: &mut Objects,
    owned: &mut Vec<u32>,
    spec: &DuotoneSpec,
) -> Obj {
    let n = spec.inks.len();
    let mut names: Vec<Obj> = spec.inks.iter().map(|ink| Obj::name(&ink.name)).collect();
    names.extend((0..3).map(|_| Obj::name("None")));
    let mut colorants = Dict::new();
    for ink in &spec.inks {
        let tint = Dict::new()
            .with("FunctionType", Obj::Int(2))
            .with("Domain", Obj::reals(&[0.0, 1.0]))
            .with("C0", Obj::reals(&[1.0, 1.0, 1.0]))
            .with("C1", Obj::reals(&ink_rgb(ink)))
            .with("N", Obj::Int(1));
        colorants.set(
            &ink.name,
            Obj::Array(vec![
                Obj::name("Separation"),
                Obj::name(&ink.name),
                Obj::name("DeviceRGB"),
                tint.into(),
            ]),
        );
    }
    let domain: Vec<f64> = (0..n + 3).flat_map(|_| [0.0, 1.0]).collect();
    let keep_preview = format!("{{{} 3 roll{}}}", n + 3, " pop".repeat(n));
    let tint = objects.add(Body::Stream(
        Dict::new()
            .with("FunctionType", Obj::Int(4))
            .with("Domain", Obj::reals(&domain))
            .with("Range", Obj::reals(&[0.0, 1.0, 0.0, 1.0, 0.0, 1.0])),
        keep_preview.into_bytes(),
    ));
    let lookup = objects.add(Body::Stream(
        Dict::new(),
        duotone_lookup(spec, crate::registered_dot_gain().as_ref()),
    ));
    owned.extend([tint, lookup]);
    let device_n = Obj::Array(vec![
        Obj::name("DeviceN"),
        Obj::Array(names),
        Obj::name("DeviceRGB"),
        Obj::Ref(tint),
        Dict::new().with("Colorants", colorants.into()).into(),
    ]);
    Obj::Array(vec![
        Obj::name("Indexed"),
        device_n,
        Obj::Int(255),
        Obj::Ref(lookup),
    ])
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_unset_curve_is_linear_and_set_points_interpolate() {
        let unset = [-1i16; 13];
        assert_eq!(transfer(&unset, 0.0), 0.0);
        assert!((transfer(&unset, 0.4) - 0.4).abs() < 1e-9);
        let mut curve = [-1i16; 13];
        curve[0] = 0;
        curve[6] = 800; // 50% → 80%
        curve[12] = 1000;
        assert!((transfer(&curve, 0.5) - 0.8).abs() < 1e-9);
        assert!((transfer(&curve, 0.25) - 0.4).abs() < 1e-9);
        assert!((transfer(&curve, 0.75) - 0.9).abs() < 1e-9);
    }

    #[test]
    fn pdf_duotone_preview_follows_dot_gain() {
        let ink = DuotoneInk {
            color: crate::InkColor {
                space: 0,
                components: [0; 4],
            },
            name: "Black".into(),
            transfer: [-1; 13],
            override_value: 0,
        };
        let spec = DuotoneSpec {
            version: 1,
            plates: 1,
            inks: vec![ink],
            dot_gain: 20,
            overprints: Vec::new(),
        };
        let gain = |percent| {
            crate::dot_gain_lookup(&pictura_color::Profile::dot_gain(percent)).expect("lookup")
        };
        let heavy = duotone_lookup(&spec, Some(&gain(30.0)));
        let light = duotone_lookup(&spec, Some(&gain(10.0)));
        // Per gray level: one ink amount, then three preview bytes.
        let mid = 128 * 4;
        assert_eq!(heavy[mid], light[mid]);
        assert!(heavy[mid + 1] < light[mid + 1]);
        let ink_amounts = |lookup: &[u8]| lookup.chunks(4).map(|row| row[0]).collect::<Vec<_>>();
        assert_eq!(ink_amounts(&heavy), ink_amounts(&light));
        assert_eq!(
            ink_amounts(&heavy),
            ink_amounts(&duotone_lookup(&spec, None))
        );
    }
}
