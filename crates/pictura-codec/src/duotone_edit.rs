use pictura_core::{PixelBuffer, Plane};

use super::{
    parse_duotone, DuotoneInk, DuotoneSpec, InkColor, DUOTONE_DATA_SIZE, OVERPRINTS_PER_PLATES,
};

pub const DUOTONE_INPUTS: [u8; 13] = [0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 95, 100];
const IDENTITY_CURVE: [i16; 13] = [0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1000];

impl InkColor {
    pub fn from_rgb(rgb: [u8; 3]) -> Self {
        let [r, g, b] = rgb.map(|value| u16::from(value) * 257);
        Self {
            space: 0,
            components: [r, g, b, 0],
        }
    }

    /// Convert supported ColorStruct values to the sRGB preview space.
    pub fn preview_rgb(self) -> Option<[u8; 3]> {
        let [a, b, c, d] = self.components;
        let byte = |value: u16| ((u32::from(value) + 128) / 257) as u8;
        match self.space {
            0 => Some([a, b, c].map(byte)),
            1 => Some(hsb_rgb(a, b, c)),
            2 => Some([a, b, c].map(|value| {
                let light = (u64::from(value) * u64::from(d) + 32_767) / 65_535;
                byte(light as u16)
            })),
            7 if a <= 10_000
                && (-12_800..=12_700).contains(&(b as i16))
                && (-12_800..=12_700).contains(&(c as i16)) =>
            {
                Some(pictura_color::model::lab_to_srgb([
                    f64::from(a) / 100.0,
                    f64::from(b as i16) / 100.0,
                    f64::from(c as i16) / 100.0,
                ]))
            }
            8 if a <= 10_000 => Some([((u32::from(a) * 255 + 5_000) / 10_000) as u8; 3]),
            _ => None,
        }
    }
}

fn hsb_rgb(hue: u16, saturation: u16, brightness: u16) -> [u8; 3] {
    let h = (f64::from(hue) * 6.0 / 65_535.0) % 6.0;
    let s = f64::from(saturation) / 65_535.0;
    let v = f64::from(brightness) / 65_535.0;
    let c = v * s;
    let x = c * (1.0 - (h % 2.0 - 1.0).abs());
    let rgb = match h as u8 {
        0 => [c, x, 0.0],
        1 => [x, c, 0.0],
        2 => [0.0, c, x],
        3 => [0.0, x, c],
        4 => [x, 0.0, c],
        _ => [c, 0.0, x],
    };
    rgb.map(|component| ((component + v - c) * 255.0).round() as u8)
}

impl DuotoneSpec {
    pub fn defaults(plates: u16) -> Option<Self> {
        if !(1..=4).contains(&plates) {
            return None;
        }
        let inks: Vec<_> = [
            ("Black", [0, 0, 0]),
            ("Warm Brown", [129, 83, 58]),
            ("Blue Gray", [107, 136, 158]),
            ("Sand", [222, 193, 149]),
        ]
        .into_iter()
        .take(plates as usize)
        .map(|(name, rgb)| DuotoneInk {
            color: InkColor::from_rgb(rgb),
            name: name.into(),
            transfer: IDENTITY_CURVE,
            override_value: 0,
        })
        .collect();
        let overprints = combination_masks(plates as usize)
            .map(|mask| {
                let mut color = [255; 3];
                for (index, ink) in inks.iter().enumerate() {
                    if mask & (1 << index) != 0 {
                        let ink = ink.color.preview_rgb().expect("default RGB ink");
                        for (out, ink) in color.iter_mut().zip(ink) {
                            *out = ((u16::from(*out) * u16::from(ink) + 127) / 255) as u8;
                        }
                    }
                }
                InkColor::from_rgb(color)
            })
            .collect();
        Some(Self {
            version: 1,
            plates,
            inks,
            dot_gain: 20,
            overprints,
        })
    }
}

fn combination_masks(plates: usize) -> impl Iterator<Item = usize> {
    (0_usize..1 << plates).filter(|mask| mask.count_ones() > 1)
}

fn ink_name(name: &str) -> Option<Vec<u8>> {
    if name.chars().any(char::is_control) || name.chars().count() > 63 {
        return None;
    }
    crate::engine_data::encode_macroman(name)
}

fn editable(spec: &DuotoneSpec) -> bool {
    let plates = spec.plates as usize;
    spec.version == 1
        && (1..=4).contains(&plates)
        && spec.inks.len() == plates
        && spec.overprints.len() == OVERPRINTS_PER_PLATES[plates - 1]
        && spec.inks.iter().all(|ink| {
            ink_name(&ink.name).is_some()
                && ink.color.preview_rgb().is_some()
                && ink.transfer.iter().enumerate().all(|(i, point)| {
                    (0..=1000).contains(point) || (i != 0 && i != 12 && *point == -1)
                })
        })
        && spec
            .overprints
            .iter()
            .all(|color| color.preview_rgb().is_some())
}

/// Validate a complete .ADO v1 settings record for editing.
pub fn decode_ado(data: &[u8]) -> Option<DuotoneSpec> {
    if data.len() != DUOTONE_DATA_SIZE {
        return None;
    }
    let spec = parse_duotone(data)?;
    let names_fit = (0..spec.plates as usize).all(|index| data[44 + index * 64] <= 63);
    (names_fit && editable(&spec)).then_some(spec)
}

/// Encode the same settings record for .ADO files and authored PSD mode data.
pub fn encode_ado(spec: &DuotoneSpec) -> Option<[u8; DUOTONE_DATA_SIZE]> {
    if !editable(spec) {
        return None;
    }
    let mut bytes = [0; DUOTONE_DATA_SIZE];
    put_u16(&mut bytes, 0, spec.version);
    put_u16(&mut bytes, 2, spec.plates);
    for (index, ink) in spec.inks.iter().enumerate() {
        put_color(&mut bytes, 4 + index * 10, ink.color);
        let name = ink_name(&ink.name)?;
        let offset = 44 + index * 64;
        bytes[offset] = name.len() as u8;
        bytes[offset + 1..offset + 1 + name.len()].copy_from_slice(&name);
        put_curve(
            &mut bytes,
            300 + index * 28,
            &ink.transfer,
            ink.override_value,
        );
    }
    for index in spec.inks.len()..4 {
        put_curve(&mut bytes, 300 + index * 28, &IDENTITY_CURVE, 0);
    }
    put_u16(&mut bytes, 412, spec.dot_gain);
    for (index, &color) in spec.overprints.iter().enumerate() {
        put_color(&mut bytes, 414 + index * 10, color);
    }
    Some(bytes)
}

fn put_u16(bytes: &mut [u8], offset: usize, value: u16) {
    bytes[offset..offset + 2].copy_from_slice(&value.to_be_bytes());
}

fn put_color(bytes: &mut [u8], offset: usize, color: InkColor) {
    put_u16(bytes, offset, color.space);
    for (index, value) in color.components.into_iter().enumerate() {
        put_u16(bytes, offset + 2 + index * 2, value);
    }
}

fn put_curve(bytes: &mut [u8], offset: usize, curve: &[i16; 13], override_value: i16) {
    for (index, &value) in curve.iter().enumerate() {
        put_u16(bytes, offset + index * 2, value as u16);
    }
    put_u16(bytes, offset + 26, override_value as u16);
}

fn curve_density(curve: &[i16; 13], input: f64) -> f64 {
    let (mut previous_input, mut previous_tint) = (0.0, f64::from(curve[0]));
    for (&coordinate, &point) in DUOTONE_INPUTS.iter().zip(curve).skip(1) {
        if point < 0 {
            continue;
        }
        let coordinate = f64::from(coordinate);
        let tint = f64::from(point);
        if input <= coordinate {
            let weight = (input - previous_input) / (coordinate - previous_input);
            return (previous_tint + weight * (tint - previous_tint)) / 1000.0;
        }
        (previous_input, previous_tint) = (coordinate, tint);
    }
    previous_tint / 1000.0
}

fn gray_input(gray: u8) -> f64 {
    f64::from(255 - gray) * 100.0 / 255.0
}

/// Map source gray samples to PSD spot samples, where zero is full ink.
pub fn duotone_spot_lut(ink: &DuotoneInk) -> [u8; 256] {
    std::array::from_fn(|gray| {
        ((1.0 - curve_density(&ink.transfer, gray_input(gray as u8))) * 255.0).round() as u8
    })
}

/// The on-screen approximation maps each gray to mutually exclusive subsets
/// of independently screened inks. The overprint colors change only this table.
pub fn duotone_preview_lut(spec: &DuotoneSpec) -> Option<[[u8; 3]; 256]> {
    if !editable(spec) {
        return None;
    }
    let plates = spec.inks.len();
    let mut solids = [[255; 3]; 16];
    for (index, ink) in spec.inks.iter().enumerate() {
        solids[1 << index] = ink.color.preview_rgb()?;
    }
    for (mask, overprint) in combination_masks(plates).zip(&spec.overprints) {
        solids[mask] = overprint.preview_rgb()?;
    }
    Some(std::array::from_fn(|gray| {
        let input = gray_input(gray as u8);
        let mut tints = [0.0; 4];
        for (tint, ink) in tints.iter_mut().zip(&spec.inks) {
            *tint = curve_density(&ink.transfer, input);
        }
        let mut output = [0.0; 3];
        for (mask, solid) in solids[..1 << plates].iter().enumerate() {
            let weight = tints[..plates]
                .iter()
                .enumerate()
                .fold(1.0, |weight, (index, &tint)| {
                    weight
                        * if mask & (1 << index) == 0 {
                            1.0 - tint
                        } else {
                            tint
                        }
                });
            for (out, &component) in output.iter_mut().zip(solid) {
                *out += weight * f64::from(component);
            }
        }
        output.map(|value| value.round() as u8)
    }))
}

pub fn duotone_preview(
    width: u32,
    height: u32,
    gray: &Plane<u8>,
    spec: &DuotoneSpec,
) -> Option<PixelBuffer> {
    let (w, h) = (width as usize, height as usize);
    let pixels = w.checked_mul(h)?;
    if pixels == 0 || gray.len() != pixels || pixels.checked_mul(3).is_none() {
        return None;
    }
    let lut = duotone_preview_lut(spec)?;
    let mut rgb = Plane::filled(w, h, 3, 255);
    let mut gray_row = vec![0; w];
    let mut rows: [Vec<u8>; 3] = std::array::from_fn(|_| vec![0; w]);
    for y in 0..h {
        gray.read_into(y * w, &mut gray_row);
        for (x, &sample) in gray_row.iter().enumerate() {
            for (row, value) in rows.iter_mut().zip(lut[usize::from(sample)]) {
                row[x] = value;
            }
        }
        for (channel, row) in rows.iter().enumerate() {
            rgb.write_rect_from(0..w, channel * h + y..channel * h + y + 1, w, row);
        }
    }
    rgb.settle();
    Some(PixelBuffer {
        width,
        height,
        channels: 3,
        data: rgb,
    })
}

pub fn matches_duotone_preview(
    width: u32,
    height: u32,
    gray: &Plane<u8>,
    rgb: &Plane<u8>,
    spec: Option<&DuotoneSpec>,
) -> bool {
    let (w, h) = (width as usize, height as usize);
    let Some(pixels) = w.checked_mul(h).filter(|&n| n != 0) else {
        return false;
    };
    if gray.len() != pixels || pixels.checked_mul(3) != Some(rgb.len()) {
        return false;
    }
    let lut = spec.and_then(duotone_preview_lut);
    let mut gray_row = vec![0; w];
    let mut row = vec![0; w];
    for y in 0..h {
        gray.read_into(y * w, &mut gray_row);
        for channel in 0..3 {
            rgb.read_into(channel * pixels + y * w, &mut row);
            if row.iter().zip(&gray_row).any(|(&actual, &gray)| {
                actual
                    != lut
                        .as_ref()
                        .map_or(gray, |lut| lut[usize::from(gray)][channel])
            }) {
                return false;
            }
        }
    }
    true
}

#[cfg(test)]
#[path = "duotone_edit_tests.rs"]
mod tests;
