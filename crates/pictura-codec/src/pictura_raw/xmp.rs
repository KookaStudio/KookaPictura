//! The Pictura Raw settings as Camera Raw `crs:` XMP, for a raw file's settings
//! record (a sidecar `.xmp`, a database record, or a DNG's embedded packet).
//!
//! Each `crs:` property maps to the `Fltr` key the settings codec already uses,
//! so reading builds `Fltr` items for `decode_items` and writing renders
//! `encode_items`: the two vocabularies share one value-type map.
//!
//! Writing patches an existing packet one property at a time and keeps every
//! other byte. ponytail: the `crs` description ends at the first `</rdf:Description>` after its start
//! tag, so a description nested inside it would misplace inserted curves.

use pictura_core::{PicturaRawSettings, HSL_RANGES};
use sha2::{Digest, Sha256};

use crate::descriptor::{get_object_item, DescValue};
use crate::smart_object::find_subslice;

use super::codec::{decode_items, encode_items};

#[derive(Clone, Copy)]
enum Form {
    /// A number written with `decimals` places, `+` on positive values when
    /// `signed`.
    Number {
        decimals: usize,
        signed: bool,
    },
    Bool,
    Text,
    WhiteBalance,
    ProcessVersion,
    Curve,
}

const INT: Form = Form::Number {
    decimals: 0,
    signed: false,
};
const SIGNED: Form = Form::Number {
    decimals: 0,
    signed: true,
};
const TENTHS: Form = Form::Number {
    decimals: 1,
    signed: true,
};

/// `(Fltr key, crs name, form)` for every control outside the HSL ranges.
const CRS_KEYS: &[(&[u8; 4], &str, Form)] = &[
    (b"PkLn", "PicturaProfileName", Form::Text),
    (b"PkLD", "PicturaProfileDistortion", INT),
    (b"PkLV", "PicturaProfileVignette", INT),
    (b"PkDA", "PicturaDistortionStrength", INT),
    (b"PkVA", "PicturaVignetteStrength", INT),
    (b"PkCA", "PicturaRemoveCa", INT),
    (b"PkTx", "Texture", SIGNED),
    (b"PkPR", "PicturaProfileRed", INT),
    (b"PkPG", "PicturaProfileGreen", INT),
    (b"PkPB", "PicturaProfileBlue", INT),
    (b"PkPA", "PicturaProfileAmount", INT),
    (b"Temp", "Temperature", INT),
    (b"Tint", "Tint", SIGNED),
    (
        b"Ex12",
        "Exposure2012",
        Form::Number {
            decimals: 2,
            signed: true,
        },
    ),
    (b"Cr12", "Contrast2012", SIGNED),
    (b"Hi12", "Highlights2012", SIGNED),
    (b"Sh12", "Shadows2012", SIGNED),
    (b"Wh12", "Whites2012", SIGNED),
    (b"Bk12", "Blacks2012", SIGNED),
    (b"Cl12", "Clarity2012", SIGNED),
    (b"Vibr", "Vibrance", SIGNED),
    (b"Strt", "Saturation", SIGNED),
    (b"WBal", "WhiteBalance", Form::WhiteBalance),
    (b"AWBV", "AutoWhiteVersion", INT),
    (b"PrVe", "ProcessVersion", Form::ProcessVersion),
    (b"CtoG", "ConvertToGrayscale", Form::Bool),
    (b"PC_S", "ParametricShadows", SIGNED),
    (b"PC_D", "ParametricDarks", SIGNED),
    (b"PC_L", "ParametricLights", SIGNED),
    (b"PC_H", "ParametricHighlights", SIGNED),
    (b"PC_1", "ParametricShadowSplit", INT),
    (b"PC_2", "ParametricMidtoneSplit", INT),
    (b"PC_3", "ParametricHighlightSplit", INT),
    (b"Crv ", "ToneCurvePV2012", Form::Curve),
    (b"CrvR", "ToneCurvePV2012Red", Form::Curve),
    (b"CrvG", "ToneCurvePV2012Green", Form::Curve),
    (b"CrvB", "ToneCurvePV2012Blue", Form::Curve),
    (b"Shrp", "Sharpness", INT),
    (b"ShpR", "SharpenRadius", TENTHS),
    (b"ShpD", "SharpenDetail", INT),
    (b"ShpM", "SharpenEdgeMasking", INT),
    (b"LNR ", "LuminanceSmoothing", INT),
    (b"LNRD", "LuminanceNoiseReductionDetail", INT),
    (b"LNRC", "LuminanceNoiseReductionContrast", INT),
    (b"CNR ", "ColorNoiseReduction", INT),
    (b"CNRD", "ColorNoiseReductionDetail", INT),
    (b"CNRS", "ColorNoiseReductionSmoothness", INT),
    (b"STSH", "SplitToningShadowHue", INT),
    (b"STSS", "SplitToningShadowSaturation", INT),
    (b"STHH", "SplitToningHighlightHue", INT),
    (b"STHS", "SplitToningHighlightSaturation", INT),
    (b"STB ", "SplitToningBalance", SIGNED),
    (b"LPEn", "LensProfileEnable", INT),
    (b"MDis", "LensManualDistortionAmount", SIGNED),
    (b"VigA", "VignetteAmount", SIGNED),
    (b"VigM", "VignetteMidpoint", SIGNED),
    (b"PerV", "PerspectiveVertical", SIGNED),
    (b"PerH", "PerspectiveHorizontal", SIGNED),
    (b"PerS", "PerspectiveScale", INT),
    (b"PerA", "PerspectiveAspect", SIGNED),
    (b"PerU", "PerspectiveUpright", INT),
    (b"PerR", "PerspectiveRotate", TENTHS),
    (b"PerX", "PerspectiveX", TENTHS),
    (b"PerY", "PerspectiveY", TENTHS),
    (b"DfPA", "DefringePurpleAmount", INT),
    (b"DPHL", "DefringePurpleHueLo", INT),
    (b"DPPH", "DefringePurpleHueHi", INT),
    (b"DfGA", "DefringeGreenAmount", INT),
    (b"DPGL", "DefringeGreenHueLo", INT),
    (b"DPGH", "DefringeGreenHueHi", INT),
    (b"GRNA", "GrainAmount", INT),
    (b"GRNS", "GrainSize", INT),
    (b"GRNF", "GrainFrequency", INT),
    (b"Dhze", "Dehaze", SIGNED),
    (b"PCVA", "PostCropVignetteAmount", SIGNED),
    (b"PCVM", "PostCropVignetteMidpoint", INT),
    (b"PCVF", "PostCropVignetteFeather", INT),
    (b"PCVR", "PostCropVignetteRoundness", SIGNED),
    (b"PCVS", "PostCropVignetteStyle", INT),
    (b"PCVH", "PostCropVignetteHighlightContrast", INT),
    (b"CamP", "CameraProfile", Form::Text),
    (b"CP_D", "CameraProfileDigest", Form::Text),
    (b"RHue", "RedHue", SIGNED),
    (b"RSat", "RedSaturation", SIGNED),
    (b"GHue", "GreenHue", SIGNED),
    (b"GSat", "GreenSaturation", SIGNED),
    (b"BHue", "BlueHue", SIGNED),
    (b"BSat", "BlueSaturation", SIGNED),
    (b"BlkB", "ShadowTint", SIGNED),
    (b"PkOp", "PicturaTools", Form::Text),
];

/// The HSL range prefixes and their `crs:` stems.
const HSL_KEYS: [(&[u8; 3], &str); 4] = [
    (b"HA_", "HueAdjustment"),
    (b"SA_", "SaturationAdjustment"),
    (b"LA_", "LuminanceAdjustment"),
    (b"GM_", "GrayMixer"),
];

/// The colour names of [`HSL_RANGES`], in the same order.
const HSL_NAMES: [&str; 8] = [
    "Red", "Orange", "Yellow", "Green", "Aqua", "Blue", "Purple", "Magenta",
];

/// The white-balance labels and the dialog's preset codes.
const WHITE_BALANCE: [(&str, &[u8; 4]); 9] = [
    ("As Shot", b"AsSh"),
    ("Auto", b"Auto"),
    ("Daylight", b"Dayl"),
    ("Cloudy", b"Clou"),
    ("Shade", b"Shad"),
    ("Tungsten", b"Tung"),
    ("Fluorescent", b"Fluo"),
    ("Flash", b"Flsh"),
    ("Custom", b"Cst "),
];

const FRESH_PACKET: &str = "<?xpacket begin=\"\u{feff}\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>\n\
<x:xmpmeta xmlns:x=\"adobe:ns:meta/\" x:xmptk=\"Kooka Pictura\">\n \
<rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">\n  \
<rdf:Description rdf:about=\"\"\n    \
xmlns:crs=\"http://ns.adobe.com/camera-raw-settings/1.0/\"\n   \
crs:Version=\"7.0\"/>\n \
</rdf:RDF>\n\
</x:xmpmeta>\n\
<?xpacket end=\"w\"?>";

const CRS_DESCRIPTION: &str = "\n  <rdf:Description rdf:about=\"\"\n    \
xmlns:crs=\"http://ns.adobe.com/camera-raw-settings/1.0/\"/>\n ";

/// Every `(Fltr key, crs name, form)`, the HSL ranges expanded.
fn all_keys() -> Vec<(Vec<u8>, String, Form)> {
    let mut keys: Vec<(Vec<u8>, String, Form)> = CRS_KEYS
        .iter()
        .map(|(key, name, form)| (key.to_vec(), name.to_string(), *form))
        .collect();
    for (prefix, stem) in HSL_KEYS {
        for (code, colour) in HSL_RANGES.iter().zip(HSL_NAMES) {
            let key = vec![prefix[0], prefix[1], prefix[2], *code];
            keys.push((key, format!("{stem}{colour}"), SIGNED));
        }
    }
    keys
}

/// The lowercase hex SHA-256 of a raw file's bytes: its settings-database key.
pub fn raw_settings_key(bytes: &[u8]) -> String {
    Sha256::digest(bytes)
        .iter()
        .map(|b| format!("{b:02x}"))
        .collect()
}

/// Every modelled control a `crs:` packet sets; a missing or unparsable
/// property leaves its control unset.
pub fn pictura_raw_from_xmp(packet: &[u8]) -> PicturaRawSettings {
    let properties = std::str::from_utf8(packet)
        .ok()
        .and_then(camera_raw_properties);
    let items: Vec<(Vec<u8>, DescValue)> = all_keys()
        .into_iter()
        .filter_map(|(key, name, form)| {
            if let Some(prop) = find_prop(packet, &name) {
                return Some((key, read_value(&packet[prop.inner.0..prop.inner.1], form)?));
            }
            let property = properties.as_ref()?.iter().find(|p| p.name == name)?;
            let fragment = format!(" {}", property.fragment);
            let prop = find_prop(fragment.as_bytes(), &name)?;
            Some((
                key,
                read_value(&fragment.as_bytes()[prop.inner.0..prop.inner.1], form)?,
            ))
        })
        .collect();
    decode_items(&items)
}

/// Reject Raw develop settings the processor cannot safely represent or execute.
pub fn validate_raw_settings_xmp(packet: &[u8]) -> Result<(), String> {
    use quick_xml::events::Event;
    use quick_xml::name::ResolveResult;
    use std::collections::HashSet;
    const CRS: &str = "http://ns.adobe.com/camera-raw-settings/1.0/";
    if packet.len() > 4 * 1024 * 1024 || std::str::from_utf8(packet).is_err() {
        return Err("Raw settings packet is too large or not UTF-8".into());
    }
    let known = all_keys();
    let mut seen = HashSet::new();
    let mut reader = quick_xml::NsReader::from_reader(packet);
    let mut events = 0usize;
    loop {
        let event = reader
            .read_event()
            .map_err(|_| "Malformed Raw settings XML".to_string())?;
        events += 1;
        if events > 100_000 {
            return Err("Raw settings XML has too many elements".into());
        }
        match event {
            Event::Start(ref element) | Event::Empty(ref element) => {
                let element_name = element.name();
                let (namespace, local) = reader.resolver().resolve_element(element_name);
                if matches!(namespace, ResolveResult::Bound(ns) if ns.as_ref() == CRS) {
                    let name = String::from_utf8_lossy(local.as_ref().as_bytes());
                    return Err(format!(
                        "Raw setting {name} has an unsupported element form"
                    ));
                }
                for attribute in element.attributes().with_checks(true) {
                    let attribute =
                        attribute.map_err(|_| "Malformed Raw settings attribute".to_string())?;
                    let (namespace, local) = reader.resolver().resolve_attribute(attribute.key);
                    if matches!(namespace, ResolveResult::Bound(ns) if ns.as_ref() == CRS) {
                        validate_raw_attribute(
                            packet,
                            attribute.key.as_ref().as_bytes(),
                            local.as_ref().as_bytes(),
                            attribute.value.as_ref().as_bytes(),
                            &known,
                            &mut seen,
                        )?;
                    }
                }
            }
            Event::DocType(_) => return Err("Raw settings XML document type is unsupported".into()),
            Event::Eof => break,
            _ => {}
        }
    }
    validate_raw_settings(&pictura_raw_from_xmp(packet))
}

fn validate_raw_attribute(
    packet: &[u8],
    qname: &[u8],
    local: &[u8],
    value: &[u8],
    known: &[(Vec<u8>, String, Form)],
    seen: &mut std::collections::HashSet<String>,
) -> Result<(), String> {
    let name = std::str::from_utf8(local).map_err(|_| "Invalid Raw settings field".to_string())?;
    if !seen.insert(name.to_string()) {
        return Err(format!("Duplicate Raw setting {name}"));
    }
    if matches!(
        name,
        "Version" | "HasSettings" | "RawFileName" | "AlreadyApplied" | "AutoWhiteVersion"
    ) {
        return Ok(());
    }
    if !qname.starts_with(b"crs:") {
        return Err(format!(
            "Raw setting {name} uses an unsupported namespace prefix"
        ));
    }
    let text = std::str::from_utf8(value)
        .map_err(|_| format!("Invalid Raw setting {name}"))?
        .trim();
    let neutral = text.is_empty()
        || text.eq_ignore_ascii_case("false")
        || (name != "PerspectiveScale" && text.parse::<f64>().is_ok_and(|value| value == 0.0))
        || (name == "PerspectiveScale" && text.parse::<f64>().is_ok_and(|v| v == 100.0));
    if let Some((_, _, form)) = known.iter().find(|(_, key, _)| key == name) {
        if read_value(value, *form).is_none() {
            return Err(format!("Malformed Raw setting {name}"));
        }
        let property =
            find_prop(packet, name).ok_or_else(|| format!("Malformed Raw setting {name}"))?;
        if packet[property.inner.0..property.inner.1].as_ptr() != value.as_ptr() {
            return Err(format!("Ambiguous Raw setting {name}"));
        }
        if name == "ProcessVersion" && !text.parse::<f64>().is_ok_and(|v| v.is_finite() && v >= 5.0)
        {
            return Err(format!("Unsupported Raw setting {name}"));
        }
        if !raw_setting_executed(name) && !neutral {
            return Err(format!("Unsupported Raw setting {name}"));
        }
        return Ok(());
    }
    if neutral {
        Ok(())
    } else {
        Err(format!("Unsupported Raw setting {name}"))
    }
}

/// Refuse typed settings whose controls are not applied by the developer.
pub fn validate_raw_settings(settings: &PicturaRawSettings) -> Result<(), String> {
    let lens = &settings.lens;
    if lens.profile_enabled.is_some_and(|x| {
        x != 0 && (x != 1 || lens.profile_distortion.is_none() || lens.profile_vignette.is_none())
    }) {
        return Err("Unsupported Raw setting LensProfileEnable".into());
    }
    for (name, value, min, max) in [
        (
            "PicturaProfileDistortion",
            lens.profile_distortion,
            -100,
            100,
        ),
        ("PicturaProfileVignette", lens.profile_vignette, -100, 100),
        (
            "PicturaDistortionStrength",
            lens.distortion_strength,
            0,
            200,
        ),
        ("PicturaVignetteStrength", lens.vignette_strength, 0, 200),
        ("PicturaRemoveCa", lens.remove_ca, 0, 1),
        (
            "PicturaProfileRed",
            settings.calibration.profile_red,
            0,
            200,
        ),
        (
            "PicturaProfileGreen",
            settings.calibration.profile_green,
            0,
            200,
        ),
        (
            "PicturaProfileBlue",
            settings.calibration.profile_blue,
            0,
            200,
        ),
        (
            "PicturaProfileAmount",
            settings.calibration.profile_amount,
            0,
            200,
        ),
        ("Texture", settings.effects.texture, -100, 100),
    ] {
        if value.is_some_and(|x| !(min..=max).contains(&x)) {
            return Err(format!("Invalid Raw setting {name}"));
        }
    }
    for (name, value, neutral) in [
        ("PerspectiveVertical", lens.perspective_vertical, 0),
        ("PerspectiveHorizontal", lens.perspective_horizontal, 0),
        ("PerspectiveScale", lens.perspective_scale, 100),
        ("PerspectiveAspect", lens.perspective_aspect, 0),
        ("PerspectiveUpright", lens.perspective_upright, 0),
    ] {
        if value.is_some_and(|value| value != neutral) {
            return Err(format!("Unsupported Raw setting {name}"));
        }
    }
    for (name, value) in [
        ("PerspectiveRotate", lens.rotate),
        ("PerspectiveX", lens.offset_x),
        ("PerspectiveY", lens.offset_y),
    ] {
        if value.is_some_and(|value| !value.is_finite() || value != 0.0) {
            return Err(format!("Unsupported Raw setting {name}"));
        }
    }
    if settings
        .calibration
        .camera_profile
        .as_deref()
        .is_some_and(|value| {
            !value.trim_matches('\0').is_empty()
                && (settings.calibration.profile_red.is_none()
                    || settings.calibration.profile_green.is_none()
                    || settings.calibration.profile_blue.is_none())
        })
        || settings
            .calibration
            .profile_digest
            .as_deref()
            .is_some_and(|value| !value.trim_matches('\0').is_empty())
    {
        return Err("Unsupported Raw setting CameraProfile".into());
    }
    if settings
        .mode
        .process_version
        .is_some_and(|value| !matches!(value, 2003 | 2010 | 2012 | 2017 | 2018))
    {
        return Err("Unsupported Raw setting ProcessVersion".into());
    }
    if settings.mode.white_balance.is_some_and(|value| {
        value != *b"AsSh"
            && value != *b"Cst "
            && (settings.basic.temperature.is_none()
                || settings.basic.tint.is_none()
                || !WHITE_BALANCE.iter().any(|(_, code)| **code == value))
    }) {
        return Err("Unsupported Raw setting WhiteBalance".into());
    }
    Ok(())
}

fn raw_setting_executed(name: &str) -> bool {
    matches!(
        name,
        "Temperature"
            | "Tint"
            | "LuminanceNoiseReductionDetail"
            | "LuminanceNoiseReductionContrast"
            | "ColorNoiseReductionDetail"
            | "ColorNoiseReductionSmoothness"
            | "PostCropVignetteRoundness"
            | "CameraProfile"
            | "LensProfileEnable"
            | "PicturaProfileName"
            | "PicturaProfileDistortion"
            | "PicturaProfileVignette"
            | "PicturaDistortionStrength"
            | "PicturaVignetteStrength"
            | "PicturaRemoveCa"
            | "Texture"
            | "PicturaProfileRed"
            | "PicturaProfileGreen"
            | "PicturaProfileBlue"
            | "PicturaProfileAmount"
            | "Exposure2012"
            | "Contrast2012"
            | "Highlights2012"
            | "Shadows2012"
            | "Whites2012"
            | "Blacks2012"
            | "Clarity2012"
            | "Vibrance"
            | "Saturation"
            | "WhiteBalance"
            | "ProcessVersion"
            | "ConvertToGrayscale"
            | "ParametricShadows"
            | "ParametricDarks"
            | "ParametricLights"
            | "ParametricHighlights"
            | "ParametricShadowSplit"
            | "ParametricMidtoneSplit"
            | "ParametricHighlightSplit"
            | "Sharpness"
            | "SharpenRadius"
            | "SharpenDetail"
            | "SharpenEdgeMasking"
            | "LuminanceSmoothing"
            | "ColorNoiseReduction"
            | "SplitToningShadowHue"
            | "SplitToningShadowSaturation"
            | "SplitToningHighlightHue"
            | "SplitToningHighlightSaturation"
            | "SplitToningBalance"
            | "LensManualDistortionAmount"
            | "VignetteAmount"
            | "VignetteMidpoint"
            | "DefringePurpleAmount"
            | "DefringePurpleHueLo"
            | "DefringePurpleHueHi"
            | "DefringeGreenAmount"
            | "DefringeGreenHueLo"
            | "DefringeGreenHueHi"
            | "GrainAmount"
            | "GrainSize"
            | "GrainFrequency"
            | "Dehaze"
            | "PostCropVignetteAmount"
            | "PostCropVignetteMidpoint"
            | "PostCropVignetteFeather"
            | "PostCropVignetteStyle"
            | "PostCropVignetteHighlightContrast"
            | "RedHue"
            | "RedSaturation"
            | "GreenHue"
            | "GreenSaturation"
            | "BlueHue"
            | "BlueSaturation"
            | "ShadowTint"
    ) || [
        "HueAdjustment",
        "SaturationAdjustment",
        "LuminanceAdjustment",
        "GrayMixer",
    ]
    .iter()
    .any(|prefix| name.starts_with(prefix))
}

#[cfg(test)]
#[path = "xmp_validation_tests.rs"]
mod validation_tests;

/// `settings` written into `existing` (or a fresh packet): each modelled
/// property replaced, inserted, or (when unset) removed, every other byte
/// kept, and `crs:HasSettings="True"`. `None` when `existing` has no
/// `rdf:RDF` element to patch.
pub fn pictura_raw_to_xmp(
    existing: Option<&[u8]>,
    settings: &PicturaRawSettings,
) -> Option<Vec<u8>> {
    let mut packet = existing.unwrap_or(FRESH_PACKET.as_bytes()).to_vec();
    if let Some(properties) = existing
        .and_then(|packet| std::str::from_utf8(packet).ok())
        .and_then(camera_raw_properties)
    {
        remove_properties(
            &mut packet,
            properties.into_iter().filter(|property| {
                !property.canonical && known_camera_raw_property(&property.name)
            }),
        );
    }
    if description_start(&packet).is_none() {
        let at = find_subslice(&packet, b"</rdf:RDF>")?;
        packet.splice(at..at, CRS_DESCRIPTION.bytes());
    }
    let items = encode_items(settings);
    for (key, name, form) in all_keys() {
        let value = get_object_item(&items, &key);
        packet = set_prop(packet, &name, form, value)?;
    }
    set_prop(
        packet,
        "HasSettings",
        Form::Bool,
        Some(&DescValue::Bool(true)),
    )
}

const CRS_NAMESPACE: &str = "http://ns.adobe.com/camera-raw-settings/1.0/";

struct CameraRawProperty {
    name: String,
    fragment: String,
    element: bool,
    canonical: bool,
    span: (usize, usize),
}

fn camera_raw_properties(packet: &str) -> Option<Vec<CameraRawProperty>> {
    if !crate::xmp::is_well_formed(packet) {
        return None;
    }
    let tree = crate::xmp::tree::read(packet, CRS_NAMESPACE);
    if tree.malformed {
        return None;
    }
    let namespaces: std::collections::BTreeMap<_, _> = tree.description_scope.into_iter().collect();
    let mut properties = Vec::new();
    for element in tree
        .elements
        .into_iter()
        .filter(|element| element.path.len() == 1)
    {
        let source = packet.get(element.start..element.end)?;
        let name = &element.path[0];
        let name_end =
            source[1..].find(|ch: char| ch.is_whitespace() || ch == '/' || ch == '>')? + 1;
        let qname = &source[1..name_end];
        let canonical = qname == format!("crs:{name}");
        let mut fragment = format!("<crs:{name}");
        let gt = tag_end(source.as_bytes(), name_end)?;
        for (prefix, namespace) in &namespaces {
            if !matches!(prefix.as_str(), "" | "xml" | "crs" | "rdf")
                && source.contains(&format!("{prefix}:"))
                && !source[..gt].contains(&format!("xmlns:{prefix}="))
            {
                fragment.push_str(&format!(" xmlns:{prefix}=\"{}\"", escape(namespace)));
            }
        }
        if source.ends_with("/>") && source[gt + 1..].is_empty() {
            fragment.push_str(&source[name_end..]);
        } else {
            let closing = source.rfind(&format!("</{qname}"))?;
            fragment.push_str(&source[name_end..closing]);
            fragment.push_str(&format!("</crs:{name}>"));
        }
        properties.push(CameraRawProperty {
            name: name.clone(),
            fragment,
            element: true,
            canonical,
            span: (element.start, element.end),
        });
    }
    for leaf in tree.leaves.into_iter().filter(|leaf| leaf.path.len() == 1) {
        let source = packet.get(leaf.span.0..leaf.span.1)?;
        if source.starts_with('<') {
            continue;
        }
        let name = &leaf.path[0];
        let tail = source.find(':')? + 1 + name.len();
        properties.push(CameraRawProperty {
            name: name.clone(),
            fragment: format!("crs:{name}{}", source.get(tail..)?),
            element: false,
            canonical: source.starts_with("crs:"),
            span: leaf.span,
        });
    }
    Some(properties)
}

fn known_camera_raw_property(name: &str) -> bool {
    name == "HasSettings" || all_keys().iter().any(|(_, property, _)| property == name)
}

fn remove_properties(packet: &mut Vec<u8>, properties: impl Iterator<Item = CameraRawProperty>) {
    let mut spans: Vec<_> = properties.map(|property| property.span).collect();
    spans.sort_unstable();
    for (begin, end) in spans.into_iter().rev() {
        let start = leading_ws(packet, begin);
        packet.drain(start..end);
    }
}

/// Whether a readable XMP packet carries Camera Raw settings, rather than
/// only unrelated metadata.
pub fn raw_xmp_has_settings(packet: &[u8]) -> bool {
    std::str::from_utf8(packet)
        .ok()
        .and_then(camera_raw_properties)
        .is_some_and(|properties| {
            properties
                .iter()
                .any(|property| match property.name.as_str() {
                    "HasSettings" => {
                        property.fragment.contains("True") || property.fragment.contains("true")
                    }
                    "Version" | "RawFileName" | "AlreadyApplied" => false,
                    _ => true,
                })
        })
}

/// Transfer Camera Raw properties into `destination`, retaining its other
/// namespaces and Camera Raw properties that the source does not name.
/// Preserve unmodelled values and complete structured properties.
pub fn merge_raw_xmp(source: &[u8], destination: Option<&[u8]>) -> Option<Vec<u8>> {
    let properties = camera_raw_properties(std::str::from_utf8(source).ok()?)?;
    let Some(destination) = destination else {
        return Some(source.to_vec());
    };
    let existing = camera_raw_properties(std::str::from_utf8(destination).ok()?)?;
    let mut packet = destination.to_vec();
    remove_properties(
        &mut packet,
        existing
            .into_iter()
            .filter(|property| properties.iter().any(|source| source.name == property.name)),
    );
    if !properties.is_empty() && description_start(&packet).is_none() {
        let at = find_subslice(&packet, b"</rdf:RDF>")?;
        packet.splice(at..at, CRS_DESCRIPTION.bytes());
    }
    for property in properties {
        if property.element {
            packet = insert_element(packet, &property.fragment)?;
        } else {
            let (start, gt) = description_start(&packet)?;
            let mut at = gt;
            while at > start && is_ws(packet[at - 1]) {
                at -= 1;
            }
            if packet[at - 1] == b'/' {
                at -= 1;
            }
            packet.splice(
                at..at,
                std::iter::once(b' ').chain(property.fragment.bytes()),
            );
        }
    }
    crate::xmp::is_well_formed(std::str::from_utf8(&packet).ok()?).then_some(packet)
}

/// A property's whole extent (with its leading whitespace) and its value text.
struct Prop {
    whole: (usize, usize),
    inner: (usize, usize),
    element: bool,
}

fn find_prop(packet: &[u8], name: &str) -> Option<Prop> {
    let needle = format!("crs:{name}");
    let needle = needle.as_bytes();
    let mut from = 0;
    while let Some(rel) = find_subslice(&packet[from..], needle) {
        let at = from + rel;
        let after = at + needle.len();
        from = after;
        if packet.get(after).copied().is_none_or(is_name_byte) || at == 0 {
            continue;
        }
        let before = packet[at - 1];
        let lead = leading_ws(packet, if before == b'<' { at - 1 } else { at });
        if before == b'<' {
            let gt = tag_end(packet, after)?;
            if packet[gt - 1] == b'/' {
                return Some(Prop {
                    whole: (lead, gt + 1),
                    inner: (gt, gt),
                    element: true,
                });
            }
            let close = format!("</crs:{name}>");
            let end = find_subslice(&packet[gt + 1..], close.as_bytes())? + gt + 1;
            return Some(Prop {
                whole: (lead, end + close.len()),
                inner: (gt + 1, end),
                element: true,
            });
        }
        if !is_ws(before) {
            continue;
        }
        let i = skip_ws(packet, after);
        if packet.get(i) != Some(&b'=') {
            continue;
        }
        let i = skip_ws(packet, i + 1);
        let quote = *packet.get(i)?;
        if quote != b'"' && quote != b'\'' {
            continue;
        }
        let end = packet[i + 1..].iter().position(|&b| b == quote)? + i + 1;
        return Some(Prop {
            whole: (lead, end + 1),
            inner: (i + 1, end),
            element: false,
        });
    }
    None
}

/// Set, keep, or remove one property. An existing value that already reads as
/// `value` is left byte-for-byte.
fn set_prop(
    mut packet: Vec<u8>,
    name: &str,
    form: Form,
    value: Option<&DescValue>,
) -> Option<Vec<u8>> {
    let existing = find_prop(&packet, name);
    let Some(value) = value else {
        if let Some(prop) = existing {
            packet.drain(prop.whole.0..prop.whole.1);
        }
        return Some(packet);
    };
    if let Some(prop) = &existing {
        let current = read_value(&packet[prop.inner.0..prop.inner.1], form);
        if current.is_some_and(|current| same_value(&current, value)) {
            return Some(packet);
        }
    }
    if let Form::Curve = form {
        let element = curve_element(name, value);
        if let Some(prop) = existing {
            packet.splice(prop.whole.0..prop.whole.1, element.bytes());
            return Some(packet);
        }
        return insert_element(packet, &element);
    }
    let text = escape(&write_value(value, form)?);
    match existing {
        // An empty element `<crs:Name/>` has no text to replace.
        Some(prop) if prop.element && packet[prop.inner.0] == b'>' => {
            let element = format!("<crs:{name}>{text}</crs:{name}>");
            let lt = prop.whole.0 + skip_ws(&packet[prop.whole.0..], 0);
            packet.splice(lt..prop.whole.1, element.bytes());
            Some(packet)
        }
        Some(prop) => {
            packet.splice(prop.inner.0..prop.inner.1, text.bytes());
            Some(packet)
        }
        None => {
            let (start, gt) = description_start(&packet)?;
            let mut k = gt;
            while k > start && is_ws(packet[k - 1]) {
                k -= 1;
            }
            let at = if packet[k - 1] == b'/' { k - 1 } else { gt };
            let attribute = format!("\n   crs:{name}=\"{text}\"");
            packet.splice(at..at, attribute.bytes());
            Some(packet)
        }
    }
}

fn insert_element(mut packet: Vec<u8>, element: &str) -> Option<Vec<u8>> {
    let (start, gt) = description_start(&packet)?;
    if packet[gt - 1] == b'/' {
        let opened = format!(">{element}\n  </rdf:Description>");
        packet.splice(gt - 1..gt + 1, opened.bytes());
        return Some(packet);
    }
    let close = find_subslice(&packet[gt..], b"</rdf:Description>")? + gt;
    let mut at = close;
    while at > start && is_ws(packet[at - 1]) {
        at -= 1;
    }
    packet.splice(at..at, element.bytes());
    Some(packet)
}

/// The start and `>` of the first `rdf:Description` start tag that carries
/// the `crs` namespace or a `crs:` attribute.
fn description_start(packet: &[u8]) -> Option<(usize, usize)> {
    let open = b"<rdf:Description";
    let mut from = 0;
    while let Some(rel) = find_subslice(&packet[from..], open) {
        let at = from + rel;
        let gt = tag_end(packet, at + open.len())?;
        let tag = &packet[at..gt];
        let crs_attribute = tag.windows(5).any(|w| is_ws(w[0]) && &w[1..] == b"crs:");
        if crs_attribute || find_subslice(tag, b"xmlns:crs").is_some() {
            return Some((at, gt));
        }
        from = gt;
    }
    None
}

fn curve_element(name: &str, value: &DescValue) -> String {
    let mut out = format!("\n   <crs:{name}>\n    <rdf:Seq>");
    if let DescValue::List(list) = value {
        let points: Vec<i64> = list
            .iter()
            .filter_map(|v| match v {
                DescValue::Long(v) => Some(i64::from(*v)),
                _ => None,
            })
            .collect();
        for [x, y] in points.as_chunks::<2>().0 {
            out.push_str(&format!("\n     <rdf:li>{x}, {y}</rdf:li>"));
        }
    }
    out.push_str(&format!("\n    </rdf:Seq>\n   </crs:{name}>"));
    out
}

fn read_value(raw: &[u8], form: Form) -> Option<DescValue> {
    if let Form::Curve = form {
        return read_curve(raw);
    }
    let text = unescape(std::str::from_utf8(raw).ok()?);
    let text = text.trim();
    match form {
        Form::Number { .. } => {
            let v: f64 = text.strip_prefix('+').unwrap_or(text).parse().ok()?;
            v.is_finite().then_some(DescValue::Double(v))
        }
        Form::Bool => match text {
            "True" | "true" => Some(DescValue::Bool(true)),
            "False" | "false" => Some(DescValue::Bool(false)),
            _ => None,
        },
        Form::Text => Some(DescValue::Text(text.to_string())),
        Form::WhiteBalance => {
            let (_, code) = WHITE_BALANCE.iter().find(|(label, _)| *label == text)?;
            Some(DescValue::Enum {
                kind: b"WBal".to_vec(),
                value: code.to_vec(),
            })
        }
        Form::ProcessVersion => {
            let v: f64 = text.parse().ok()?;
            let year = if v >= 11.0 {
                2018
            } else if v >= 10.0 {
                2017
            } else if v >= 6.7 {
                2012
            } else if v >= 5.7 {
                2010
            } else {
                2003
            };
            Some(DescValue::Long(year))
        }
        Form::Curve => None,
    }
}

fn read_curve(raw: &[u8]) -> Option<DescValue> {
    let mut points = Vec::new();
    let mut from = 0;
    while let Some(rel) = find_subslice(&raw[from..], b"<rdf:li>") {
        let start = from + rel + b"<rdf:li>".len();
        let end = find_subslice(&raw[start..], b"</rdf:li>")? + start;
        let item = std::str::from_utf8(&raw[start..end]).ok()?;
        let (x, y) = item.split_once(',')?;
        points.push(DescValue::Long(x.trim().parse().ok()?));
        points.push(DescValue::Long(y.trim().parse().ok()?));
        from = end;
    }
    (!points.is_empty()).then_some(DescValue::List(points))
}

fn write_value(value: &DescValue, form: Form) -> Option<String> {
    let number = match value {
        DescValue::Long(v) => Some(f64::from(*v)),
        DescValue::Double(v) => Some(*v),
        _ => None,
    };
    match form {
        Form::Number { decimals, signed } => {
            let text = format!("{:.decimals$}", number?);
            let shown: f64 = text.parse().ok()?;
            // `-0.2` at no decimals prints `-0`; write it as `0`.
            let text = if shown == 0.0 {
                format!("{:.decimals$}", 0.0)
            } else {
                text
            };
            Some(if signed && shown > 0.0 {
                format!("+{text}")
            } else {
                text
            })
        }
        Form::Bool => match value {
            DescValue::Bool(true) => Some("True".into()),
            DescValue::Bool(false) => Some("False".into()),
            _ => None,
        },
        Form::Text => match value {
            DescValue::Text(text) => Some(text.trim_end_matches('\0').to_string()),
            _ => None,
        },
        Form::WhiteBalance => match value {
            DescValue::Enum { value, .. } => WHITE_BALANCE
                .iter()
                .find(|(_, code)| code.as_slice() == value.as_slice())
                .map(|(label, _)| label.to_string()),
            _ => None,
        },
        Form::ProcessVersion => Some(
            match number? as i32 {
                2003 => "5.0",
                2010 => "5.7",
                2017 => "10.0",
                2018 => "11.0",
                _ => "6.7",
            }
            .to_string(),
        ),
        Form::Curve => None,
    }
}

/// Whether an existing value already says what `wanted` says.
fn same_value(current: &DescValue, wanted: &DescValue) -> bool {
    let number = |v: &DescValue| match v {
        DescValue::Long(v) => Some(f64::from(*v)),
        DescValue::Double(v) => Some(*v),
        _ => None,
    };
    match (number(current), number(wanted)) {
        (Some(a), Some(b)) => (a - b).abs() < 1e-9,
        _ => match (current, wanted) {
            (DescValue::Text(a), DescValue::Text(b)) => a == b.trim_end_matches('\0'),
            _ => current == wanted,
        },
    }
}

fn escape(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    for c in text.chars() {
        match c {
            '&' => out.push_str("&amp;"),
            '<' => out.push_str("&lt;"),
            '>' => out.push_str("&gt;"),
            '"' => out.push_str("&quot;"),
            '\'' => out.push_str("&apos;"),
            c => out.push(c),
        }
    }
    out
}

fn unescape(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    let mut rest = text;
    while let Some(at) = rest.find('&') {
        out.push_str(&rest[..at]);
        rest = &rest[at..];
        let Some(semi) = rest.find(';') else {
            break;
        };
        let entity = &rest[1..semi];
        let decoded = match entity {
            "amp" => Some('&'),
            "lt" => Some('<'),
            "gt" => Some('>'),
            "quot" => Some('"'),
            "apos" => Some('\''),
            _ => entity
                .strip_prefix("#x")
                .map(|hex| u32::from_str_radix(hex, 16).ok())
                .unwrap_or_else(|| entity.strip_prefix('#').and_then(|d| d.parse().ok()))
                .and_then(char::from_u32),
        };
        match decoded {
            Some(c) => {
                out.push(c);
                rest = &rest[semi + 1..];
            }
            None => {
                out.push('&');
                rest = &rest[1..];
            }
        }
    }
    out.push_str(rest);
    out
}

/// The index of the `>` closing the start tag that continues at `from`,
/// skipping any `>` inside quoted attribute values.
fn tag_end(packet: &[u8], from: usize) -> Option<usize> {
    let mut quote = 0u8;
    for (i, &b) in packet.iter().enumerate().skip(from) {
        if quote != 0 {
            if b == quote {
                quote = 0;
            }
        } else if b == b'"' || b == b'\'' {
            quote = b;
        } else if b == b'>' {
            return Some(i);
        }
    }
    None
}

fn leading_ws(packet: &[u8], mut at: usize) -> usize {
    while at > 0 && is_ws(packet[at - 1]) {
        at -= 1;
    }
    at
}

fn is_ws(b: u8) -> bool {
    matches!(b, b' ' | b'\t' | b'\r' | b'\n')
}

fn is_name_byte(b: u8) -> bool {
    b.is_ascii_alphanumeric() || b == b'_' || b == b'-'
}

fn skip_ws(packet: &[u8], mut i: usize) -> usize {
    while packet.get(i).copied().is_some_and(is_ws) {
        i += 1;
    }
    i
}
