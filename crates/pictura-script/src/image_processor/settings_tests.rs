use super::settings::DialogSettings;
use serde_json::json;

fn saved_settings() -> serde_json::Value {
    json!({
        "version": 1, "source": 1, "set": "Set", "action": "Rotate",
        "processorSourceFolder": "/tmp/source", "processorDestination": "/tmp/output",
        "processorCopyright": "Notice", "processorJpeg": true, "processorPsd": true,
        "processorTiff": false, "processorJpegResize": true, "processorPsdResize": false,
        "processorTiffResize": false, "processorSrgb": true, "processorCompatibility": true,
        "processorLzw": false, "processorAction": true, "processorIcc": true, "processorRawSettings": true,
        "processorQuality": 3, "processorJpegWidth": 800, "processorJpegHeight": 400,
        "processorPsdWidth": 600, "processorPsdHeight": 300,
        "processorTiffWidth": 1, "processorTiffHeight": 1
    })
}

#[test]
fn dialog_json_round_trips_and_converts_to_engine_settings() {
    let json = saved_settings();
    let form = DialogSettings::from_json(&json.to_string()).unwrap();
    assert_eq!(serde_json::to_value(&form).unwrap(), json);
    let output = form.output_settings().unwrap();
    assert!(output.jpeg.enabled && output.psd.enabled && !output.tiff.enabled);
    assert_eq!(output.jpeg.resize.unwrap().width, 800);
    assert_eq!(output.psd.resize, None);
    assert_eq!(output.quality, 3);
    assert!(output.convert_srgb && output.include_icc);
    assert!(form.raw_settings);
}

#[test]
fn dialog_json_rejects_bad_schema_without_clamping() {
    for (field, value) in [
        ("version", json!(2)),
        ("source", json!(3)),
        ("processorJpegWidth", json!(0)),
        ("processorQuality", json!(13)),
        ("processorIcc", json!("yes")),
    ] {
        let mut json = saved_settings();
        json[field] = value;
        assert!(
            DialogSettings::from_json(&json.to_string()).is_err(),
            "{field}"
        );
    }
}

#[test]
fn dialog_json_accepts_empty_action_in_nonempty_set() {
    let mut json = saved_settings();
    json["action"] = json!("");
    json["processorAction"] = json!(false);
    let form = DialogSettings::from_json(&json.to_string()).unwrap();
    assert_eq!(serde_json::to_value(form).unwrap(), json);
}
