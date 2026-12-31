use crate::adjustment_params::fields as loc;
use crate::budget::DecodeBudget;
use crate::layer_content_budget::{self, ContentError::Malformed, ContentResult};
use crate::DescValue;
use pictura_core::{
    Adjustment, BlackWhiteParams, ExposureParams, HueRange, HueSaturationParams, LevelsChannel,
    LevelsParams, PhotoFilterParams, ShadowsHighlightsOptions, ShadowsHighlightsParams,
    VibranceParams,
};
use pictura_core::{AdjustmentData, FillContent};

/// `SoCo`: the standard PSD solid-color fill descriptor. A version-16
/// `DescriptorBlock` whose `Clr ` object carries `Rd  `/`Grn `/`Bl  ` `doub`
/// values on the `0..=255` scale; each is rounded and clamped, and alpha is
/// forced to 255 (the descriptor has none). Missing key, wrong type,
/// non-finite value, or a parse error is `None`, never a panic.
pub fn decode_solid_fill(d: &[u8]) -> Option<FillContent> {
    let obj = layer_content_budget::read_descriptor(d, &mut DecodeBudget::unlimited()).ok()??;
    solid_fill_from_desc(&obj)
}

pub fn solid_fill_from_desc(obj: &DescValue) -> Option<FillContent> {
    let clr = desc_item(obj, b"Clr ")?;
    if !matches!(clr, DescValue::Object { .. }) {
        return None;
    }
    let component = |key: &[u8]| -> Option<u8> {
        match desc_item(clr, key) {
            Some(DescValue::Double(c)) if c.is_finite() => Some(c.round().clamp(0.0, 255.0) as u8),
            _ => None,
        }
    };
    Some(FillContent::Solid([
        component(b"Rd  ")?,
        component(b"Grn ")?,
        component(b"Bl  ")?,
        255,
    ]))
}

pub fn be_u16(d: &[u8], at: usize) -> Option<u16> {
    let s = d.get(at..at + 2)?;
    Some(u16::from_be_bytes([s[0], s[1]]))
}

pub fn be_i16(d: &[u8], at: usize) -> Option<i16> {
    Some(be_u16(d, at)? as i16)
}

pub(crate) fn be_f32(d: &[u8], at: usize) -> Option<f32> {
    let s = d.get(at..at + 4)?;
    Some(f32::from_be_bytes([s[0], s[1], s[2], s[3]]))
}

pub fn be_u32(d: &[u8], at: usize) -> Option<u32> {
    let s = d.get(at..at + 4)?;
    Some(u32::from_be_bytes([s[0], s[1], s[2], s[3]]))
}

/// `levl`: `u16 version` (2) then 29 five-`u16` records (input black, input
/// white, output black, output white, gamma × 100). Record 0 is the composite;
/// records 1–3 are red, green, and blue, kept when they differ from identity.
/// The rest (CMYK's fourth plate and the unused tail) are ignored.
pub fn decode_levels(d: &[u8]) -> Option<Adjustment> {
    if be_u16(d, 0)? != 2 {
        return None;
    }
    let composite = levels_record(d, 0)?;
    // A short block (some writers stop after the composite) or a zero-filled
    // record has no channel adjustment.
    let channel = |k: usize| {
        let record = d.get(loc::levels_start(k)..loc::levels_start(k + 1));
        if record.is_none_or(|bytes| bytes.iter().all(|&b| b == 0)) {
            return Some(None);
        }
        let record = levels_record(d, k)?;
        Some((record != LEVELS_IDENTITY).then_some(record))
    };
    Some(Adjustment::Levels(LevelsParams {
        input_black: composite.input_black,
        input_white: composite.input_white,
        gamma: composite.gamma,
        output_black: composite.output_black,
        output_white: composite.output_white,
        red: channel(1)?,
        green: channel(2)?,
        blue: channel(3)?,
    }))
}

const LEVELS_IDENTITY: LevelsChannel = LevelsChannel {
    input_black: 0,
    input_white: 255,
    gamma: 1.0,
    output_black: 0,
    output_white: 255,
};

/// `levl` record `k`, or `None` when it is out of range or invalid.
fn levels_record(d: &[u8], k: usize) -> Option<LevelsChannel> {
    let [ib, iw, ob, ow, g] = loc::levels(k);
    let input_black = ib.read(d)?;
    let input_white = iw.read(d)?;
    let output_black = ob.read(d)?;
    let output_white = ow.read(d)?;
    let gamma = g.read(d)?;
    if input_black >= input_white || gamma == 0 {
        return None;
    }
    if [input_black, input_white, output_black, output_white]
        .into_iter()
        .any(|v| v > 255)
    {
        return None;
    }
    Some(LevelsChannel {
        input_black: input_black as u8,
        input_white: input_white as u8,
        gamma: gamma as f64 / 100.0,
        output_black: output_black as u8,
        output_white: output_white as u8,
    })
}

/// `hue2` (and legacy `hue `): version `u16`, Colorize flag `u8`, pad,
/// colorization (3×i16), the master Hue/Saturation/Lightness triplet (3×i16),
/// then six 14-byte colour-range records (Reds … Magentas): the band's four hue
/// points (4×i16) and its Hue/Saturation/Lightness (3×i16). Ranges carrying an
/// edit or a non-default band are kept; a band stored as all zeros reads as
/// CS6's default band.
///
/// Kooka marks its own Colorize state in the pad byte with
/// [`HUE2_COLORIZE_MARKER`], so an all-zero colorization triple stays Colorize
/// on. Older Kooka files (which wrote flag 1 unconditionally without the marker)
/// and Photoshop files with flag 1 and an all-zero triple still read as relative.
pub fn decode_hue_saturation(d: &[u8]) -> Option<Adjustment> {
    decode_hue_saturation_using(d, &mut DecodeBudget::unlimited()).ok()
}

pub(crate) fn decode_hue_saturation_using(
    d: &[u8],
    budget: &mut DecodeBudget,
) -> ContentResult<Adjustment> {
    if be_u16(d, 0).ok_or(Malformed)? != 2 {
        return Err(Malformed);
    }
    let flag = *d.get(loc::COLORIZE_FLAG).ok_or(Malformed)? != 0;
    let marker = *d.get(loc::COLORIZE_MARKER).ok_or(Malformed)?;
    let colorize_hue = loc::COLORIZE[0].read(d).ok_or(Malformed)?;
    let colorize_saturation = loc::COLORIZE[1].read(d).ok_or(Malformed)?;
    let colorize_lightness = loc::COLORIZE[2].read(d).ok_or(Malformed)?;
    let colorize = flag
        && (marker == HUE2_COLORIZE_MARKER
            || [colorize_hue, colorize_saturation, colorize_lightness] != [0, 0, 0]);
    if colorize
        && (!(0..=360).contains(&colorize_hue)
            || !(0..=100).contains(&colorize_saturation)
            || !(-100..=100).contains(&colorize_lightness))
    {
        return Err(Malformed);
    }
    let master = loc::hue_settings(0);
    let hue = master[0].read(d).ok_or(Malformed)?;
    let saturation = master[1].read(d).ok_or(Malformed)?;
    let lightness = master[2].read(d).ok_or(Malformed)?;
    if !(-180..=180).contains(&hue)
        || !(-100..=100).contains(&saturation)
        || !(-100..=100).contains(&lightness)
    {
        return Err(Malformed);
    }
    let mut ranges = Vec::new();
    for (k, default) in HUE_RANGE_BANDS.iter().enumerate() {
        let at = loc::hue_range(k);
        // An older or truncated block stops after Master.
        let Some(record) = d.get(at..at + 14) else {
            break;
        };
        let v = |i: usize| i16::from_be_bytes([record[2 * i], record[2 * i + 1]]);
        let [h, s, l] = loc::hue_settings(k + 1);
        let hue = h.read(d).ok_or(Malformed)?;
        let saturation = s.read(d).ok_or(Malformed)?;
        let lightness = l.read(d).ok_or(Malformed)?;
        let band = if record[..8].iter().all(|&b| b == 0) {
            *default
        } else {
            [v(0), v(1), v(2), v(3)]
        };
        if (hue, saturation, lightness) == (0, 0, 0) && band == *default {
            continue;
        }
        if !(-180..=180).contains(&hue)
            || !(-100..=100).contains(&saturation)
            || !(-100..=100).contains(&lightness)
        {
            return Err(Malformed);
        }
        layer_content_budget::push(
            &mut ranges,
            HueRange {
                slot: k as u8,
                begin_ramp: band[0],
                begin_sustain: band[1],
                end_sustain: band[2],
                end_ramp: band[3],
                hue,
                saturation,
                lightness,
            },
            budget,
            "hue adjustment ranges",
        )?;
    }
    Ok(Adjustment::HueSaturation(HueSaturationParams {
        hue,
        saturation,
        lightness,
        colorize,
        colorize_hue,
        colorize_saturation,
        colorize_lightness,
        ranges,
    }))
}

/// Marks a Kooka-written `hue2` Colorize flag in the block's pad byte so an
/// all-zero colorization triple is not mistaken for the legacy Kooka flag-1
/// encoding. Photoshop and psd-tools ignore the pad byte.
pub const HUE2_COLORIZE_MARKER: u8 = 0x4B;

/// CS6's default colour-range bands, Reds through Magentas, as (begin ramp,
/// begin sustain, end sustain, end ramp) in degrees.
pub const HUE_RANGE_BANDS: [[i16; 4]; 6] = [
    [315, 345, 15, 45],
    [15, 45, 75, 105],
    [75, 105, 135, 165],
    [135, 165, 195, 225],
    [195, 225, 255, 285],
    [255, 285, 315, 345],
];

/// Read one `hue2` range record's band degrees (`0..=5`, Reds … Magentas).
pub fn hue_saturation_band(data: &AdjustmentData, range: usize) -> Option<[i16; 4]> {
    if !matches!(&data.key, b"hue2" | b"hue ") || range >= HUE_RANGE_BANDS.len() {
        return None;
    }
    let at = loc::hue_range(range);
    let record = data.data.get(at..at + 8)?;
    if record.iter().all(|&b| b == 0) {
        return Some(HUE_RANGE_BANDS[range]);
    }
    let v = |i: usize| i16::from_be_bytes([record[2 * i], record[2 * i + 1]]);
    Some([v(0), v(1), v(2), v(3)])
}

/// Replace one `hue2` range record's band degrees. The band must be in
/// `0..=360`, not all zeros (an all-zero record reads as the default band), and
/// ordered cyclically (`begin_ramp -> begin_sustain -> end_sustain ->
/// end_ramp`) within one turn.
pub fn set_hue_saturation_band(
    data: &AdjustmentData,
    range: usize,
    band: [i16; 4],
) -> Option<AdjustmentData> {
    if !matches!(&data.key, b"hue2" | b"hue ") || range >= HUE_RANGE_BANDS.len() {
        return None;
    }
    decode_hue_saturation(&data.data)?;
    let at = loc::hue_range(range);
    if data.data.len() < at + 8
        || band.iter().any(|v| !(0..=360).contains(v))
        || band == [0, 0, 0, 0]
    {
        return None;
    }
    let rel = |v: i16| (i32::from(v) - i32::from(band[0])).rem_euclid(360);
    let (b, c, d) = (rel(band[1]), rel(band[2]), rel(band[3]));
    if b > c || c > d || d >= 360 {
        return None;
    }
    let mut out = data.clone();
    let mut bytes: Vec<u8> = out.data.iter().copied().collect();
    for (i, v) in band.iter().enumerate() {
        bytes[at + 2 * i..at + 2 * i + 2].copy_from_slice(&v.to_be_bytes());
    }
    out.data = bytes.into();
    decode_hue_saturation(&out.data).map(|_| out)
}

/// `expA`: `u16` version (= 1), then big-endian `f32` exposure, offset, and
/// gamma.
pub fn decode_exposure(d: &[u8]) -> Option<Adjustment> {
    if be_u16(d, 0)? != 1 {
        return None;
    }
    let exposure = loc::floats(0).read(d)? as f64;
    let offset = loc::floats(1).read(d)? as f64;
    let gamma = loc::floats(2).read(d)? as f64;
    if !exposure.is_finite() || !offset.is_finite() || !gamma.is_finite() || gamma <= 0.0 {
        return None;
    }
    Some(Adjustment::Exposure(ExposureParams {
        exposure,
        offset,
        gamma,
    }))
}

/// `phfl` version 2: `u16` version, `u16` colour space (ignored), four `u16`
/// colour components (first three = R, G, B; fourth ignored), `u32` density,
/// `u8` luminosity. A colour space other than RGB is decoded as RGB.
/// Version 3: three `be_u32` CIE XYZ values (offsets 2/6/10), `u32` density
/// (14), `u8` luminosity (18).
///
/// ponytail: the version-2 block length is flexible — only the 17 field bytes
/// are read, so an unpadded 17–19 byte payload still decodes while 20-byte
/// writers round-trip.
pub fn decode_photo_filter(d: &[u8]) -> Option<Adjustment> {
    let version = be_u16(d, 0)?;
    let color = match version {
        2 => {
            let [r, g, b] = loc::PHOTO_RGB;
            [
                u8::try_from(r.read(d)?).ok()?,
                u8::try_from(g.read(d)?).ok()?,
                u8::try_from(b.read(d)?).ok()?,
            ]
        }
        3 => xyz_d50_to_srgb_u8([be_u32(d, 2)?, be_u32(d, 6)?, be_u32(d, 10)?]),
        _ => return None,
    };
    let (amount, preserve) = loc::photo_filter(version == 3);
    let density = amount.read(d)?;
    let preserve_luminosity = *d.get(preserve)? != 0;
    if density > 100 {
        return None;
    }
    Some(Adjustment::PhotoFilter(PhotoFilterParams {
        color,
        density: density as f64,
        preserve_luminosity,
    }))
}

// ponytail: 16.16 scale and D50 white are unproven without a CS6 v3 fixture;
// layout grounded on psd-tools. If a real file disagrees, only the scale
// constant / white adaptation changes, not the field layout.
fn xyz_d50_to_srgb_u8(xyz: [u32; 3]) -> [u8; 3] {
    let scale = |v: u32| v as f64 / 65536.0;
    crate::xyz_d50_to_srgb_u8([scale(xyz[0]), scale(xyz[1]), scale(xyz[2])])
}

/// `vibA`: descriptor block with `vibrance` and the legacy `Strt` (saturation)
/// integer keys. Missing keys are 0; wrong types and out-of-range values are
/// rejected so a corrupt file cannot silently render a different adjustment.
pub fn decode_vibrance(d: &[u8]) -> Option<Adjustment> {
    super::adjustment_descriptor(
        b"vibA",
        super::Descriptor::Raw(d),
        &mut DecodeBudget::unlimited(),
    )
    .ok()
}

pub fn vibrance_from_desc(obj: &DescValue) -> Option<Adjustment> {
    let vibrance = desc_long_or(obj, loc::VIBRANCE, 0.0)?;
    let saturation = desc_long_or(obj, loc::SATURATION, 0.0)?;
    if !(-100.0..=100.0).contains(&vibrance) || !(-100.0..=100.0).contains(&saturation) {
        return None;
    }
    Some(Adjustment::Vibrance(VibranceParams {
        vibrance: vibrance as i16,
        saturation: saturation as i16,
    }))
}

/// `shdH`: two big-endian `u16` amounts, Shadows then Highlights, each
/// `0..=100`. An out-of-range amount is rejected so a corrupt file cannot render
/// a different adjustment.
pub fn decode_shadows_highlights(d: &[u8]) -> Option<Adjustment> {
    let shadows = loc::SHADOW_AMOUNT.read(d)?;
    let highlights = loc::HIGHLIGHT_AMOUNT.read(d)?;
    if shadows > 100 || highlights > 100 {
        return None;
    }
    Some(Adjustment::ShadowsHighlights(ShadowsHighlightsParams {
        shadows_amount: shadows as f64,
        highlights_amount: highlights as f64,
        local: None,
    }))
}

/// `shd2`: the amounts and version followed by fixed-width local settings.
pub fn decode_shadows_highlights_local(d: &[u8]) -> Option<Adjustment> {
    if d.len() != 24 || be_u16(d, 4)? != 1 {
        return None;
    }
    let params = ShadowsHighlightsParams {
        shadows_amount: f64::from(loc::SHADOW_AMOUNT.read(d)?),
        highlights_amount: f64::from(loc::HIGHLIGHT_AMOUNT.read(d)?),
        local: Some(ShadowsHighlightsOptions {
            shadows_width: f64::from(loc::SHADOW_WIDTH.read(d)?),
            shadows_radius: f64::from(loc::SHADOW_RADIUS.read(d)?),
            highlights_width: f64::from(loc::HIGHLIGHT_WIDTH.read(d)?),
            highlights_radius: f64::from(loc::HIGHLIGHT_RADIUS.read(d)?),
            brightness: f64::from(loc::LOCAL_BRIGHTNESS.read(d)?),
            color_correction: f64::from(loc::COLOR_CORRECTION.read(d)?),
            midtone_contrast: f64::from(loc::MIDTONE_CONTRAST.read(d)?),
            black_clip: f64::from(loc::BLACK_CLIP.read(d)?) / 100.0,
            white_clip: f64::from(loc::WHITE_CLIP.read(d)?) / 100.0,
        }),
    };
    params
        .is_valid()
        .then_some(Adjustment::ShadowsHighlights(params))
}

/// `blwh`: descriptor block with the six channel-percentage longs, a `useTint`
/// bool, and a nested `Clr ` `tintColor` object whose `Rd  `/`Grn `/`Bl  `
/// doubles are 0..1. Missing numeric keys default to the reference's Black & White
/// defaults; absent `tintColor` is black.
pub fn decode_black_white(d: &[u8]) -> Option<Adjustment> {
    super::adjustment_descriptor(
        b"blwh",
        super::Descriptor::Raw(d),
        &mut DecodeBudget::unlimited(),
    )
    .ok()
}

pub fn black_white_from_desc(obj: &DescValue) -> Option<Adjustment> {
    let channel = |(key, default)| desc_long_or(obj, key, default);
    let [r, y, g, c, b, m] = loc::BW.map(channel);
    let [red, yellow, green, cyan, blue, magenta] = [r?, y?, g?, c?, b?, m?];
    if [red, yellow, green, cyan, blue, magenta]
        .into_iter()
        .any(|v| !(-200.0..=300.0).contains(&v))
    {
        return None;
    }
    let tint = match desc_item(obj, loc::TINT) {
        Some(DescValue::Bool(b)) => *b,
        Some(_) => return None,
        None => false,
    };
    let tint_color = match desc_item(obj, loc::TINT_COLOR) {
        Some(value) => decode_tint_color(value)?,
        None => [0, 0, 0],
    };
    Some(Adjustment::BlackWhite(BlackWhiteParams {
        red,
        yellow,
        green,
        cyan,
        blue,
        magenta,
        tint,
        tint_color,
    }))
}

pub fn decode_tint_color(value: &DescValue) -> Option<[u8; 3]> {
    if !matches!(value, DescValue::Object { .. }) {
        return None;
    }
    let component = |key: &[u8]| -> Option<u8> {
        match desc_item(value, key) {
            None => Some(0),
            Some(DescValue::Double(c)) => Some((c * 255.0).round().clamp(0.0, 255.0) as u8),
            Some(_) => None,
        }
    };
    Some([
        component(b"Rd  ")?,
        component(b"Grn ")?,
        component(b"Bl  ")?,
    ])
}

pub fn desc_item<'a>(obj: &'a DescValue, key: &[u8]) -> Option<&'a DescValue> {
    let DescValue::Object { items, .. } = obj else {
        return None;
    };
    items
        .iter()
        .find(|(k, _)| k.as_slice() == key)
        .map(|(_, v)| v)
}

/// Read a `long` item as `f64`; `None` when the key is present but not a long.
fn desc_long_or(obj: &DescValue, key: &[u8], default: f64) -> Option<f64> {
    match desc_item(obj, key) {
        None => Some(default),
        Some(DescValue::Long(n)) => Some(*n as f64),
        Some(_) => None,
    }
}

// --- Encoders for the same subset ------------------------------------------
//
// These build the raw `AdjustmentData` the decoder above reads, so the app can
// create adjustment layers in memory. Byte layouts mirror psd-tools' adjustment
// structs (the independent oracle the codec fixtures come from); each is the
// minimal block for the key, not a full re-implementation of the reference's writer.

/// `nvrt`: Invert carries no payload.
pub fn encode_invert() -> AdjustmentData {
    AdjustmentData {
        key: *b"nvrt",
        data: Vec::new().into(),
    }
}

/// `post`: a `u16` levels value (2..=255) plus 2 pad bytes (psd-tools
/// `ShortIntegerElement`, `H2x`). Out-of-range input is clamped.
pub fn encode_posterize(levels: u8) -> AdjustmentData {
    encode_short(*b"post", levels.clamp(2, 255) as u16)
}

/// `thrs`: a `u16` level (1..=255) plus 2 pad bytes. Out-of-range input is clamped.
pub fn encode_threshold(level: u8) -> AdjustmentData {
    encode_short(*b"thrs", level.clamp(1, 255) as u16)
}

/// `hue2`: version (2), Colorize flag (1), pad, colorization (3×i16), then the
/// master Hue/Saturation/Lightness triplet (3×i16), followed by the six
/// per-band range records (6 × 7 i16) that the reference stores.
pub fn encode_hue_saturation(hue: i16, saturation: i16, lightness: i16) -> AdjustmentData {
    encode_hue_saturation_params(&HueSaturationParams {
        hue,
        saturation,
        lightness,
        colorize: false,
        colorize_hue: 0,
        colorize_saturation: 0,
        colorize_lightness: 0,
        ranges: Vec::new(),
    })
    .expect("master-only Hue/Saturation always encodes")
}

/// As [`encode_hue_saturation`], carrying Colorize and the range bands. Returns
/// `None` when more than six ranges are present or two share a slot.
pub fn encode_hue_saturation_params(p: &HueSaturationParams) -> Option<AdjustmentData> {
    if p.ranges.len() > HUE_RANGE_BANDS.len() {
        return None;
    }
    let mut by_slot: [Option<&HueRange>; 6] = [None; 6];
    for r in &p.ranges {
        let slot = usize::from(r.slot);
        let target = by_slot.get_mut(slot)?;
        if target.replace(r).is_some() {
            return None;
        }
    }
    let mut data = Vec::with_capacity(100);
    data.extend_from_slice(&2u16.to_be_bytes());
    data.push(u8::from(p.colorize));
    data.push(if p.colorize { HUE2_COLORIZE_MARKER } else { 0 });
    for v in [
        p.colorize_hue.clamp(0, 360),
        p.colorize_saturation.clamp(0, 100),
        p.colorize_lightness.clamp(-100, 100),
    ] {
        data.extend_from_slice(&v.to_be_bytes());
    }
    for v in [
        p.hue.clamp(-180, 180),
        p.saturation.clamp(-100, 100),
        p.lightness.clamp(-100, 100),
    ] {
        data.extend_from_slice(&v.to_be_bytes());
    }
    for (slot, default_band) in HUE_RANGE_BANDS.iter().enumerate() {
        let (band, edits) = match by_slot[slot] {
            Some(r) => (
                [r.begin_ramp, r.begin_sustain, r.end_sustain, r.end_ramp],
                [
                    r.hue.clamp(-180, 180),
                    r.saturation.clamp(-100, 100),
                    r.lightness.clamp(-100, 100),
                ],
            ),
            None => (*default_band, [0, 0, 0]),
        };
        for v in band.into_iter().chain(edits) {
            data.extend_from_slice(&v.to_be_bytes());
        }
    }
    Some(AdjustmentData {
        key: *b"hue2",
        data: data.into(),
    })
}

/// `phfl`: the version-2 fixed struct the decoder reads. `density` clamps to
/// `0..=100`; the colour space and fourth component are zero, and three pad
/// bytes round the block to 20.
pub fn encode_photo_filter(
    color: [u8; 3],
    density: f64,
    preserve_luminosity: bool,
) -> AdjustmentData {
    let density = density.clamp(0.0, 100.0).round() as u32;
    let mut data = Vec::with_capacity(20);
    data.extend_from_slice(&2u16.to_be_bytes());
    data.extend_from_slice(&0u16.to_be_bytes());
    for c in color {
        data.extend_from_slice(&(c as u16).to_be_bytes());
    }
    data.extend_from_slice(&0u16.to_be_bytes());
    data.extend_from_slice(&density.to_be_bytes());
    data.push(u8::from(preserve_luminosity));
    data.extend_from_slice(&[0u8; 3]);
    AdjustmentData {
        key: *b"phfl",
        data: data.into(),
    }
}

/// `SoCo`: the standard PSD solid-color fill descriptor. `Clr ` is an
/// `RGBC` object carrying the three components as `doub` values on the
/// `0..=255` scale. The descriptor has no alpha, so fills authored through
/// this encoder are opaque; use `encode_fill_content` when alpha must survive.
pub fn encode_solid_color_fill(color: [u8; 3]) -> AdjustmentData {
    let clr = DescValue::Object {
        name: String::new(),
        class_id: b"RGBC".to_vec(),
        items: [b"Rd  ", b"Grn ", b"Bl  "]
            .into_iter()
            .zip(color)
            .map(|(key, c)| (key.to_vec(), DescValue::Double(c as f64)))
            .collect(),
    };
    let desc = DescValue::Object {
        name: String::new(),
        class_id: b"SoCo".to_vec(),
        items: vec![(b"Clr ".to_vec(), clr)],
    };
    AdjustmentData {
        key: *b"SoCo",
        data: crate::write_descriptor(&desc).into(),
    }
}

/// `H2x` payload: a big-endian `u16` value plus two zero pad bytes.
fn encode_short(key: [u8; 4], value: u16) -> AdjustmentData {
    let mut data = value.to_be_bytes().to_vec();
    data.extend_from_slice(&[0, 0]);
    AdjustmentData {
        key,
        data: data.into(),
    }
}

/// Pictura-owned versioned block. Adobe layer interchange is unverified.
pub fn encode_clarity_dehaze(p: pictura_core::ClarityDehazeParams) -> AdjustmentData {
    let mut data = 1u16.to_be_bytes().to_vec();
    data.extend_from_slice(&p.clarity.to_be_bytes());
    data.extend_from_slice(&p.dehaze.to_be_bytes());
    AdjustmentData {
        key: *b"PkCD",
        data: data.into(),
    }
}

pub(super) fn decode_clarity_dehaze(data: &[u8]) -> Option<Adjustment> {
    if data.len() != 6 || be_u16(data, 0)? != 1 {
        return None;
    }
    let params = pictura_core::ClarityDehazeParams {
        clarity: loc::CLARITY.read(data)?,
        dehaze: loc::DEHAZE.read(data)?,
    };
    params
        .is_valid()
        .then_some(Adjustment::ClarityDehaze(params))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn hue_saturation_colorize_round_trips() {
        let params = HueSaturationParams {
            hue: 10,
            saturation: 20,
            lightness: 30,
            colorize: true,
            colorize_hue: 210,
            colorize_saturation: 25,
            colorize_lightness: -10,
            ranges: vec![HueRange {
                slot: 0,
                begin_ramp: 300,
                begin_sustain: 330,
                end_sustain: 0,
                end_ramp: 30,
                hue: 12,
                saturation: 0,
                lightness: 0,
            }],
        };
        let block = encode_hue_saturation_params(&params).unwrap();
        assert_eq!(
            crate::decode_adjustment(&block),
            Some(Adjustment::HueSaturation(params))
        );

        let mut legacy = encode_hue_saturation(10, 20, 30);
        legacy.data[2] = 1;
        legacy.data[4..10].fill(0);
        let Some(Adjustment::HueSaturation(decoded)) = crate::decode_adjustment(&legacy) else {
            panic!("legacy hue2 decodes");
        };
        assert!(!decoded.colorize, "flag 1 with zero triple stays relative");
        assert_eq!(
            (decoded.hue, decoded.saturation, decoded.lightness),
            (10, 20, 30)
        );

        let gray = HueSaturationParams {
            hue: 0,
            saturation: 0,
            lightness: 0,
            colorize: true,
            colorize_hue: 0,
            colorize_saturation: 0,
            colorize_lightness: 0,
            ranges: Vec::new(),
        };
        let gray_block = encode_hue_saturation_params(&gray).unwrap();
        assert_eq!(gray_block.data[3], HUE2_COLORIZE_MARKER);
        assert_eq!(
            crate::decode_adjustment(&gray_block),
            Some(Adjustment::HueSaturation(gray)),
            "Kooka marker keeps an all-zero colorize triple on"
        );
    }

    #[test]
    fn hue_saturation_band_round_trips() {
        let block = encode_hue_saturation(0, 0, 0);
        assert_eq!(hue_saturation_band(&block, 0), Some([315, 345, 15, 45]));
        let edited = set_hue_saturation_band(&block, 0, [300, 330, 0, 30]).unwrap();
        assert_eq!(hue_saturation_band(&edited, 0), Some([300, 330, 0, 30]));
        assert!(set_hue_saturation_band(&block, 0, [0, 0, 0, 0]).is_none());
        assert!(set_hue_saturation_band(&block, 0, [0, 30, 20, 45]).is_none());
        assert!(set_hue_saturation_band(&block, 0, [0, -1, 20, 45]).is_none());
        assert!(set_hue_saturation_band(&block, 6, [0, 30, 60, 90]).is_none());
    }

    #[test]
    fn hue_saturation_moved_band_keeps_its_slot_without_an_edit() {
        let block = encode_hue_saturation(0, 0, 0);
        let moved = set_hue_saturation_band(&block, 1, [300, 330, 0, 30]).unwrap();
        let Some(Adjustment::HueSaturation(params)) = crate::decode_adjustment(&moved) else {
            panic!("moved band decodes");
        };
        assert_eq!(params.ranges.len(), 1);
        assert_eq!(params.ranges[0].slot, 1);
        assert_eq!(
            (
                params.ranges[0].begin_ramp,
                params.ranges[0].begin_sustain,
                params.ranges[0].end_sustain,
                params.ranges[0].end_ramp
            ),
            (300, 330, 0, 30)
        );
        let reencoded = encode_hue_saturation_params(&params).unwrap();
        assert_eq!(hue_saturation_band(&reencoded, 1), Some([300, 330, 0, 30]));
        assert_eq!(hue_saturation_band(&reencoded, 0), Some([315, 345, 15, 45]));
        assert_eq!(
            crate::decode_adjustment(&reencoded),
            Some(Adjustment::HueSaturation(params))
        );
    }

    #[test]
    fn hue_saturation_encode_refuses_extra_or_duplicate_slots() {
        let range = HueRange {
            slot: 0,
            begin_ramp: 0,
            begin_sustain: 10,
            end_sustain: 20,
            end_ramp: 30,
            hue: 10,
            saturation: 0,
            lightness: 0,
        };
        let params = HueSaturationParams {
            hue: 0,
            saturation: 0,
            lightness: 0,
            colorize: false,
            colorize_hue: 0,
            colorize_saturation: 0,
            colorize_lightness: 0,
            ranges: vec![range],
        };
        let mut duplicate = params.clone();
        duplicate.ranges.push(range);
        assert!(encode_hue_saturation_params(&duplicate).is_none());

        let mut too_many = params.clone();
        too_many.ranges = (0u8..7).map(|slot| HueRange { slot, ..range }).collect();
        assert!(encode_hue_saturation_params(&too_many).is_none());
    }
}
