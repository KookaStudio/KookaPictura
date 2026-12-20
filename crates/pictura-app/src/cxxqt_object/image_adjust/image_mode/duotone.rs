use std::pin::Pin;

use cxx_qt::CxxQtType;
use cxx_qt_lib::{QByteArray, QString};
use pictura_codec::{DuotoneInk, DuotoneSpec, InkColor, DUOTONE_DATA_SIZE};
use serde::Deserialize;
use serde_json::{json, Value};

use super::{imp, PictureView};

#[derive(Deserialize)]
struct Settings {
    version: u16,
    plates: u16,
    dot_gain: u16,
    inks: Vec<InkSettings>,
    overprints: Vec<ColorSettings>,
}

#[derive(Deserialize)]
struct InkSettings {
    name: String,
    color: ColorSettings,
    transfer: [i16; 13],
    override_value: i16,
}

#[derive(Deserialize)]
struct ColorSettings {
    space: u16,
    components: [u16; 4],
}

impl From<ColorSettings> for InkColor {
    fn from(value: ColorSettings) -> Self {
        Self {
            space: value.space,
            components: value.components,
        }
    }
}

fn settings_from_json(settings: &QString) -> Option<DuotoneSpec> {
    let source = settings.to_string();
    if source.len() > 8192 {
        return None;
    }
    let settings: Settings = serde_json::from_str(&source).ok()?;
    if settings.inks.len() > 4 || settings.overprints.len() > 11 {
        return None;
    }
    Some(DuotoneSpec {
        version: settings.version,
        plates: settings.plates,
        dot_gain: settings.dot_gain,
        inks: settings
            .inks
            .into_iter()
            .map(|ink| DuotoneInk {
                name: ink.name,
                color: ink.color.into(),
                transfer: ink.transfer,
                override_value: ink.override_value,
            })
            .collect(),
        overprints: settings
            .overprints
            .into_iter()
            .map(InkColor::from)
            .collect(),
    })
}

fn color_json(color: InkColor) -> Value {
    json!({
        "space": color.space,
        "components": color.components,
        "rgb": color.preview_rgb().unwrap_or([0; 3]),
    })
}

fn settings_json(spec: &DuotoneSpec) -> QString {
    let inks: Vec<_> = spec
        .inks
        .iter()
        .map(|ink| {
            json!({
                "name": ink.name,
                "color": color_json(ink.color),
                "transfer": ink.transfer,
                "override_value": ink.override_value,
            })
        })
        .collect();
    let overprints: Vec<_> = spec.overprints.iter().copied().map(color_json).collect();
    let json = json!({
        "version": spec.version,
        "plates": spec.plates,
        "dot_gain": spec.dot_gain,
        "inks": inks,
        "overprints": overprints,
    });
    QString::from(json.to_string().as_str())
}

pub(super) fn duotone_options_available(view: &PictureView) -> bool {
    let rust = view.rust();
    !rust.session.read_only()
        && rust
            .session
            .doc
            .as_ref()
            .is_some_and(pictura_render::document_ops::can_edit_duotone)
}

pub(super) fn duotone_default_settings(plates: i32) -> QString {
    u16::try_from(plates)
        .ok()
        .and_then(DuotoneSpec::defaults)
        .map_or_else(QString::default, |spec| settings_json(&spec))
}

pub(super) fn duotone_document_settings(view: &PictureView) -> QString {
    let rust = view.rust();
    let Some(doc) = rust
        .session
        .doc
        .as_ref()
        .filter(|doc| pictura_render::document_ops::can_edit_duotone(doc))
    else {
        return QString::default();
    };
    pictura_render::document_ops::duotone_document_options(doc)
        .or_else(|| DuotoneSpec::defaults(1))
        .map_or_else(QString::default, |spec| settings_json(&spec))
}

pub(super) fn duotone_decode_preset(bytes: &QByteArray) -> QString {
    pictura_codec::decode_ado(bytes.as_slice())
        .map_or_else(QString::default, |spec| settings_json(&spec))
}

pub(super) fn duotone_encode_preset(settings: &QString) -> QByteArray {
    settings_from_json(settings)
        .as_ref()
        .and_then(pictura_codec::encode_ado)
        .map_or_else(QByteArray::default, |bytes| {
            QByteArray::from(bytes.as_slice())
        })
}

pub(super) fn preview_duotone_options(mut view: Pin<&mut PictureView>, settings: &QString) -> bool {
    let Some(spec) = settings_from_json(settings) else {
        return false;
    };
    let previewed = {
        let mut rust = view.as_mut().rust_mut();
        if rust.session.read_only() {
            return false;
        }
        let Some(mut preview) = rust.mode_preview_base() else {
            return false;
        };
        let ok = pictura_render::document_ops::convert_to_duotone(&mut preview, &spec).is_ok();
        if ok {
            rust.session.doc.set(Some(preview));
        }
        ok
    };
    if previewed {
        view.as_mut().recomposite();
    }
    previewed
}

pub(super) fn commit_duotone_options(view: Pin<&mut PictureView>, bytes: &QByteArray) -> bool {
    if bytes.as_slice().len() != DUOTONE_DATA_SIZE {
        return view.document_preflight_refusal(pictura_error::ErrorCode::InvalidArg);
    }
    let Some(spec) = pictura_codec::decode_ado(bytes.as_slice()) else {
        return view.document_preflight_refusal(pictura_error::ErrorCode::InvalidArg);
    };
    imp::commit_mode_edit(view, imp::HISTORY_LABEL, move |doc| {
        pictura_render::document_ops::convert_to_duotone(doc, &spec)
    })
}
