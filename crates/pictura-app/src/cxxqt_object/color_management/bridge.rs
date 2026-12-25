//! Color Settings profile catalogue and `.csf` bridge verbs.

use super::imp::{install_picker, intent_from_code};
use super::profiles;
use super::settings_file::{self, SettingsFileValues};
use super::*;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use ffi::{ColorProfileRow, ColorSettingsCsf};
use pictura_codec::{ConversionOptions, Policy, Profile};

pub fn set_color_settings_profiles(
    mut view: Pin<&mut PictureView>,
    cmyk_policy: i32,
    gray_policy: i32,
    working_cmyk: &QString,
    working_gray: &QString,
    working_spot: &QString,
    intent: i32,
    bpc: bool,
    dither: bool,
    ask_mismatch: bool,
    ask_missing: bool,
) {
    let profile = profiles::profile_icc(&working_cmyk.to_string())
        .or_else(|| profiles::profile_icc(profiles::CMYK_DEFAULT))
        .unwrap_or_else(|| Profile::coated_cmyk().to_icc());
    let gray = profiles::profile_icc(&working_gray.to_string())
        .or_else(|| profiles::profile_icc(profiles::GRAY_DEFAULT))
        .unwrap_or_else(|| Profile::gray_gamma22().to_icc());
    let spot = profiles::profile_icc(&working_spot.to_string())
        .or_else(|| profiles::profile_icc(profiles::SPOT_DEFAULT))
        .unwrap_or_else(|| Profile::dot_gain(20.0).to_icc());
    let options = ConversionOptions {
        intent: intent_from_code(intent),
        black_point_compensation: bpc,
        dither,
    };
    {
        let mut rust = view.as_mut().rust_mut();
        if let Some(policy) = Policy::from_code(cmyk_policy) {
            rust.colors.set_cmyk_policy(policy);
        }
        if let Some(policy) = Policy::from_code(gray_policy) {
            rust.colors.set_gray_policy(policy);
        }
        pictura_codec::set_working_spaces(Some(&gray), Some(&spot));
        rust.colors.set_working_cmyk(profile.clone());
        rust.colors.set_working_gray(gray);
        rust.colors.set_working_spot(spot);
        rust.colors.set_conversion_options(options);
        rust.colors.set_ask_mismatch_open(ask_mismatch);
        rust.colors.set_ask_missing_open(ask_missing);
    }
    install_picker(&profile, options);
}

pub fn registered_working_spaces() -> QStringList {
    let name = |icc: Option<Vec<u8>>| {
        icc.as_deref()
            .and_then(pictura_codec::profile_description)
            .unwrap_or_default()
    };
    [
        name(pictura_codec::registered_working_gray()),
        name(pictura_codec::registered_working_spot()),
    ]
    .iter()
    .map(|name| QString::from(name.as_str()))
    .collect()
}

pub fn gray_policy(view: &PictureView) -> i32 {
    view.rust().colors.gray_policy().to_code()
}

pub fn color_profile_choices(space: i32, include_installed: bool) -> Vec<ColorProfileRow> {
    profiles::choices(space, include_installed)
        .into_iter()
        .map(|row| ColorProfileRow {
            id: QString::from(row.id.as_str()),
            name: QString::from(row.name.as_str()),
            installed: row.installed,
            space: row.space,
        })
        .collect()
}

pub fn color_profile_name(id: &QString) -> QString {
    profiles::profile_name(&id.to_string())
        .map(|name| QString::from(name.as_str()))
        .unwrap_or_default()
}

pub fn color_settings_csf_save(path: &QString, values: &ColorSettingsCsf) -> QString {
    let values = SettingsFileValues {
        rgb_profile: values.rgb_profile.to_string(),
        cmyk_profile: values.cmyk_profile.to_string(),
        gray_profile: values.gray_profile.to_string(),
        spot_profile: values.spot_profile.to_string(),
        rgb_policy: values.rgb_policy,
        cmyk_policy: values.cmyk_policy,
        gray_policy: values.gray_policy,
        render_intent: values.render_intent,
        bpc: values.bpc,
        dither: values.dither,
        ask_mismatch_open: values.ask_mismatch_open,
        ask_missing_open: values.ask_missing_open,
        text_gamma_enabled: values.text_gamma_enabled,
        text_gamma: values.text_gamma,
        error: String::new(),
        unsupported: Vec::new(),
    };
    let error = settings_file::save_csf(&path.to_string(), &values);
    QString::from(error.as_str())
}

pub fn color_settings_csf_load(path: &QString) -> ColorSettingsCsf {
    let loaded = settings_file::load_csf(&path.to_string());
    ColorSettingsCsf {
        rgb_profile: QString::from(loaded.rgb_profile.as_str()),
        cmyk_profile: QString::from(loaded.cmyk_profile.as_str()),
        gray_profile: QString::from(loaded.gray_profile.as_str()),
        spot_profile: QString::from(loaded.spot_profile.as_str()),
        rgb_policy: loaded.rgb_policy,
        cmyk_policy: loaded.cmyk_policy,
        gray_policy: loaded.gray_policy,
        render_intent: loaded.render_intent,
        bpc: loaded.bpc,
        dither: loaded.dither,
        ask_mismatch_open: loaded.ask_mismatch_open,
        ask_missing_open: loaded.ask_missing_open,
        text_gamma_enabled: loaded.text_gamma_enabled,
        text_gamma: loaded.text_gamma,
        error: QString::from(loaded.error.as_str()),
        unsupported: loaded
            .unsupported
            .into_iter()
            .map(|item| QString::from(item.as_str()))
            .collect::<QStringList>(),
    }
}
