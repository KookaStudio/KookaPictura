//! Application mapping for `.csf` Color Settings files.

use super::profiles::{self, SPACE_CMYK, SPACE_GRAY, SPACE_RGB, SPACE_SPOT};
use pictura_codec::preset_library::csf::{
    self, ColorSettingsFile, Intent, Policy as CsfPolicy, Space,
};
use std::fs;
use std::path::Path;

const EXT_MAGIC: &[u8; 4] = b"KPCS";
const EXT_VERSION: u8 = 1;
const EXT_LEN: usize = 19;

#[derive(Debug, Clone, PartialEq)]
pub(super) struct SettingsFileValues {
    pub rgb_profile: String,
    pub cmyk_profile: String,
    pub gray_profile: String,
    pub spot_profile: String,
    pub rgb_policy: i32,
    pub cmyk_policy: i32,
    pub gray_policy: i32,
    pub render_intent: i32,
    pub bpc: bool,
    pub dither: bool,
    pub ask_mismatch_open: bool,
    pub ask_missing_open: bool,
    pub text_gamma_enabled: bool,
    pub text_gamma: f64,
    pub error: String,
    pub unsupported: Vec<String>,
}

impl Default for SettingsFileValues {
    fn default() -> Self {
        Self {
            rgb_profile: profiles::RGB_DEFAULT.to_owned(),
            cmyk_profile: profiles::CMYK_DEFAULT.to_owned(),
            gray_profile: profiles::GRAY_DEFAULT.to_owned(),
            spot_profile: profiles::SPOT_DEFAULT.to_owned(),
            rgb_policy: 0,
            cmyk_policy: 0,
            gray_policy: 0,
            render_intent: 1,
            bpc: true,
            dither: true,
            ask_mismatch_open: false,
            ask_missing_open: false,
            text_gamma_enabled: true,
            text_gamma: 1.45,
            error: String::new(),
            unsupported: Vec::new(),
        }
    }
}

struct Extension {
    rgb_policy: i32,
    cmyk_policy: i32,
    gray_policy: i32,
    ask_mismatch_open: bool,
    ask_missing_open: bool,
    text_gamma_enabled: bool,
    text_gamma: f64,
}

fn normalize_policy(code: i32) -> i32 {
    if (0..=2).contains(&code) {
        code
    } else {
        0
    }
}

fn normalize_gamma(value: f64) -> f64 {
    if value.is_finite() {
        value.clamp(1.0, 2.2)
    } else {
        1.45
    }
}

fn encode_extension(values: &SettingsFileValues) -> Vec<u8> {
    let mut out = Vec::with_capacity(EXT_LEN);
    out.extend_from_slice(EXT_MAGIC);
    out.push(EXT_VERSION);
    out.push(normalize_policy(values.rgb_policy) as u8);
    out.push(normalize_policy(values.cmyk_policy) as u8);
    out.push(normalize_policy(values.gray_policy) as u8);
    out.push(u8::from(values.ask_mismatch_open));
    out.push(u8::from(values.ask_missing_open));
    out.push(u8::from(values.text_gamma_enabled));
    out.extend_from_slice(&normalize_gamma(values.text_gamma).to_be_bytes());
    out
}

fn decode_extension(bytes: &[u8]) -> Option<Extension> {
    if bytes.len() < EXT_LEN || &bytes[..4] != EXT_MAGIC || bytes[4] != EXT_VERSION {
        return None;
    }
    let gamma = f64::from_be_bytes(bytes[11..19].try_into().ok()?);
    if !gamma.is_finite() {
        return None;
    }
    Some(Extension {
        rgb_policy: normalize_policy(i32::from(bytes[5])),
        cmyk_policy: normalize_policy(i32::from(bytes[6])),
        gray_policy: normalize_policy(i32::from(bytes[7])),
        ask_mismatch_open: bytes[8] != 0,
        ask_missing_open: bytes[9] != 0,
        text_gamma_enabled: bytes[10] != 0,
        text_gamma: normalize_gamma(gamma),
    })
}

fn intent_from_code(code: i32) -> Intent {
    match code {
        0 => Intent::Perceptual,
        2 => Intent::Saturation,
        3 => Intent::AbsoluteColorimetric,
        _ => Intent::RelativeColorimetric,
    }
}

fn intent_code(intent: Intent) -> i32 {
    match intent {
        Intent::Perceptual => 0,
        Intent::Saturation => 2,
        Intent::AbsoluteColorimetric => 3,
        Intent::RelativeColorimetric => 1,
    }
}

fn set_policy(file: &mut ColorSettingsFile, space: Space, code: i32) {
    if normalize_policy(code) == 1 {
        let _ = file.set_policy(space, CsfPolicy::Convert);
    }
}

fn profile_icc(id: &str, label: &str) -> Result<Vec<u8>, String> {
    profiles::profile_icc(id)
        .ok_or_else(|| format!("Cannot resolve the {label} working profile: {id}"))
}

pub(super) fn save_csf(path: &str, values: &SettingsFileValues) -> String {
    let mut file = ColorSettingsFile::default();
    for (space, id, label) in [
        (Space::Rgb, &values.rgb_profile, "RGB"),
        (Space::Cmyk, &values.cmyk_profile, "CMYK"),
        (Space::Gray, &values.gray_profile, "Gray"),
        (Space::Spot, &values.spot_profile, "Spot"),
    ] {
        let bytes = match profile_icc(id, label) {
            Ok(bytes) => bytes,
            Err(error) => return error,
        };
        if let Err(error) = file.set_profile(space, &bytes) {
            return format!("Cannot write the {label} working profile: {error}");
        }
    }
    set_policy(&mut file, Space::Rgb, values.rgb_policy);
    set_policy(&mut file, Space::Cmyk, values.cmyk_policy);
    set_policy(&mut file, Space::Gray, values.gray_policy);
    file.set_intent(intent_from_code(values.render_intent));
    file.set_black_point_compensation(values.bpc);
    file.set_dither(values.dither);
    file.set_extension(&encode_extension(values));
    let bytes = match csf::encode(&file) {
        Ok(bytes) => bytes,
        Err(error) => return format!("Cannot encode the Color Settings file: {error}"),
    };
    if let Some(parent) = Path::new(path).parent() {
        if !parent.as_os_str().is_empty() {
            if let Err(error) = fs::create_dir_all(parent) {
                return format!("Cannot create the Color Settings folder: {error}");
            }
        }
    }
    match fs::write(path, bytes) {
        Ok(()) => String::new(),
        Err(error) => format!("Cannot write the Color Settings file: {error}"),
    }
}

fn key_string(key: &[u8; 4]) -> String {
    key.iter()
        .map(|byte| {
            if byte.is_ascii_graphic() {
                char::from(*byte)
            } else {
                '.'
            }
        })
        .collect()
}

fn policy_code(file: &ColorSettingsFile, space: Space, out: &mut SettingsFileValues) -> i32 {
    match file.policy(space) {
        Some(CsfPolicy::Convert) => 1,
        Some(CsfPolicy::Other(value)) => {
            let key = match space {
                Space::Rgb => "pRGB",
                Space::Cmyk => "pCMY",
                Space::Gray => "pGry",
                Space::Spot => "pSpt",
            };
            out.unsupported
                .push(format!("{key}:{}", key_string(&value)));
            0
        }
        None => 0,
    }
}

fn profile_for(
    file: &ColorSettingsFile,
    space: Space,
    space_code: i32,
    key: &str,
    out: &mut SettingsFileValues,
) -> String {
    let Some(bytes) = file.profile(space) else {
        out.unsupported.push(format!("{key}:missing"));
        return profiles::space_default(space_code).to_owned();
    };
    let id = profiles::profile_id_for(space_code, bytes);
    if space_code == SPACE_RGB && id != profiles::RGB_DEFAULT {
        out.unsupported.push("wRGB:unsupported".to_owned());
        return profiles::RGB_DEFAULT.to_owned();
    }
    id
}

pub(super) fn load_csf(path: &str) -> SettingsFileValues {
    let mut out = SettingsFileValues::default();
    let bytes = match fs::read(path) {
        Ok(bytes) => bytes,
        Err(error) => {
            out.error = format!("Cannot read the Color Settings file: {error}");
            return out;
        }
    };
    let file = match csf::decode(&bytes) {
        Ok(file) => file,
        Err(error) => {
            out.error = format!("Invalid Color Settings file: {error}");
            return out;
        }
    };
    for key in file.unsupported_keys() {
        out.unsupported.push(key_string(&key));
    }
    out.rgb_profile = profile_for(&file, Space::Rgb, SPACE_RGB, "wRGB", &mut out);
    out.cmyk_profile = profile_for(&file, Space::Cmyk, SPACE_CMYK, "wCMY", &mut out);
    out.gray_profile = profile_for(&file, Space::Gray, SPACE_GRAY, "wGry", &mut out);
    out.spot_profile = profile_for(&file, Space::Spot, SPACE_SPOT, "wSpt", &mut out);
    out.rgb_policy = policy_code(&file, Space::Rgb, &mut out);
    out.cmyk_policy = policy_code(&file, Space::Cmyk, &mut out);
    out.gray_policy = policy_code(&file, Space::Gray, &mut out);
    out.render_intent = file.intent().map_or(1, intent_code);
    out.bpc = file.black_point_compensation().unwrap_or(true);
    out.dither = file.dither().unwrap_or(true);
    if let Some(extension) = file.extension() {
        match decode_extension(extension) {
            Some(extension) => {
                out.rgb_policy = extension.rgb_policy;
                out.cmyk_policy = extension.cmyk_policy;
                out.gray_policy = extension.gray_policy;
                out.ask_mismatch_open = extension.ask_mismatch_open;
                out.ask_missing_open = extension.ask_missing_open;
                out.text_gamma_enabled = extension.text_gamma_enabled;
                out.text_gamma = extension.text_gamma;
            }
            None => out.unsupported.push("PtCs:invalid".to_owned()),
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn temp_path(name: &str) -> std::path::PathBuf {
        let stamp = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        std::env::temp_dir().join(format!("pictura-csf-{}-{stamp}-{name}", std::process::id()))
    }

    #[test]
    fn csf_save_load_round_trips_private_settings() {
        let path = temp_path("round-trip.csf");
        let path_str = path.to_str().unwrap();
        let saved = SettingsFileValues {
            cmyk_profile: "builtin:coated-cmyk".to_owned(),
            gray_profile: "builtin:gray-gamma-1.8".to_owned(),
            spot_profile: "builtin:dot-gain-30".to_owned(),
            rgb_policy: 0,
            cmyk_policy: 2,
            gray_policy: 1,
            render_intent: 0,
            bpc: false,
            dither: false,
            ask_mismatch_open: true,
            ask_missing_open: true,
            text_gamma_enabled: false,
            text_gamma: 1.80,
            ..SettingsFileValues::default()
        };
        assert_eq!(save_csf(path_str, &saved), "");
        let loaded = load_csf(path_str);
        assert_eq!(loaded.error, "");
        assert_eq!(loaded.unsupported, Vec::<String>::new());
        assert_eq!(loaded.rgb_profile, profiles::RGB_DEFAULT);
        assert_eq!(loaded.cmyk_profile, saved.cmyk_profile);
        assert_eq!(loaded.gray_profile, saved.gray_profile);
        assert_eq!(loaded.spot_profile, saved.spot_profile);
        assert_eq!(loaded.rgb_policy, saved.rgb_policy);
        assert_eq!(loaded.cmyk_policy, saved.cmyk_policy);
        assert_eq!(loaded.gray_policy, saved.gray_policy);
        assert_eq!(loaded.render_intent, saved.render_intent);
        assert!(!loaded.bpc);
        assert!(!loaded.dither);
        assert!(loaded.ask_mismatch_open);
        assert!(loaded.ask_missing_open);
        assert!(!loaded.text_gamma_enabled);
        assert!((loaded.text_gamma - 1.80).abs() < 1e-9);
        let decoded = csf::decode(&fs::read(&path).unwrap()).unwrap();
        assert_eq!(decoded.policy(Space::Cmyk), None);
        assert_eq!(decoded.policy(Space::Gray), Some(CsfPolicy::Convert));
        let _ = fs::remove_file(path);
    }

    #[test]
    fn csf_load_missing_profile_uses_placeholder() {
        let path = temp_path("missing-profile.csf");
        let mut file = ColorSettingsFile::default();
        file.set_profile(
            Space::Rgb,
            &profiles::profile_icc(profiles::RGB_DEFAULT).unwrap(),
        )
        .unwrap();
        file.set_intent(Intent::Perceptual);
        fs::write(&path, csf::encode(&file).unwrap()).unwrap();
        let loaded = load_csf(path.to_str().unwrap());
        assert_eq!(loaded.error, "");
        assert_eq!(loaded.gray_profile, profiles::GRAY_DEFAULT);
        assert_eq!(loaded.cmyk_profile, profiles::CMYK_DEFAULT);
        assert!(loaded.unsupported.contains(&"wGry:missing".to_owned()));
        assert!(loaded.unsupported.contains(&"wCMY:missing".to_owned()));
        assert_eq!(loaded.render_intent, 0);
        let _ = fs::remove_file(path);
    }
}
