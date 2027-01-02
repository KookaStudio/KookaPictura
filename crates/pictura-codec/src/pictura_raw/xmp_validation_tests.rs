use super::validate_raw_settings_xmp;

fn packet(attributes: &str) -> Vec<u8> {
    format!(r#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:crs="http://ns.adobe.com/camera-raw-settings/1.0/" xmlns:custom="urn:other" {attributes}/></rdf:RDF></x:xmpmeta>"#).into_bytes()
}

#[test]
fn raw_validation_tolerates_non_develop_metadata() {
    let data = packet(
        r#"crs:Version="7.0" crs:HasSettings="True" crs:Exposure2012="+0.50" custom:rating="x" crs:Texture="0""#,
    );
    assert!(validate_raw_settings_xmp(&data).is_ok());
}

#[test]
fn raw_validation_reports_malformed_known_and_unsupported_nondefault() {
    let malformed = packet(r#"crs:Exposure2012="not-a-number""#);
    assert!(validate_raw_settings_xmp(&malformed)
        .unwrap_err()
        .contains("Exposure2012"));
    let unsupported = packet(r#"crs:LensBlurAmount="25""#);
    assert!(validate_raw_settings_xmp(&unsupported)
        .unwrap_err()
        .contains("LensBlurAmount"));
}

#[test]
fn raw_validation_rejects_unhandled_crs_alias_and_malformed_xml() {
    let alias = br#"<rdf:Description xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#" xmlns:r="http://ns.adobe.com/camera-raw-settings/1.0/" r:Exposure2012="1"/>"#;
    assert!(validate_raw_settings_xmp(alias)
        .unwrap_err()
        .contains("Exposure2012"));
    assert!(validate_raw_settings_xmp(b"<broken").is_err());
}

#[test]
fn raw_validation_rejects_unexecuted_controls_and_duplicate_properties() {
    for field in ["PerspectiveVertical", "LensProfileEnable"] {
        let data = packet(&format!("crs:{field}=\"1\""));
        assert!(validate_raw_settings_xmp(&data)
            .unwrap_err()
            .contains(field));
    }
    let duplicate = packet(r#"crs:Exposure2012="1" crs:Exposure2012="2""#);
    assert!(validate_raw_settings_xmp(&duplicate).is_err());
}

#[test]
fn raw_validation_rejects_comment_decoy_before_real_property() {
    let data = br#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><!-- crs:Exposure2012="1" --><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:crs="http://ns.adobe.com/camera-raw-settings/1.0/" crs:Exposure2012="bad"/></rdf:RDF></x:xmpmeta>"#;
    assert!(validate_raw_settings_xmp(data)
        .unwrap_err()
        .contains("Exposure2012"));
}

#[test]
fn typed_raw_validation_rejects_unexecuted_controls() {
    let mut settings = pictura_core::PicturaRawSettings::default();
    settings.lens.perspective_scale = Some(100);
    assert!(super::validate_raw_settings(&settings).is_ok());
    settings.lens.perspective_vertical = Some(1);
    assert!(super::validate_raw_settings(&settings)
        .unwrap_err()
        .contains("PerspectiveVertical"));
    settings.lens.perspective_vertical = None;
    settings.lens.profile_enabled = Some(1);
    assert!(super::validate_raw_settings(&settings)
        .unwrap_err()
        .contains("LensProfileEnable"));
    settings.lens.profile_enabled = None;
    settings.calibration.camera_profile = Some("Other".into());
    assert!(super::validate_raw_settings(&settings)
        .unwrap_err()
        .contains("CameraProfile"));
}

#[test]
fn raw_validation_rejects_nonfinite_process_version() {
    let invalid = packet(r#"crs:ProcessVersion="NaN""#);
    assert!(validate_raw_settings_xmp(&invalid)
        .unwrap_err()
        .contains("ProcessVersion"));
}

#[test]
fn raw_validation_perspective_scale_uses_one_hundred_as_neutral() {
    let default = packet(r#"crs:PerspectiveScale="100""#);
    assert!(validate_raw_settings_xmp(&default).is_ok());
    let invalid = packet(r#"crs:PerspectiveScale="0""#);
    assert!(validate_raw_settings_xmp(&invalid)
        .unwrap_err()
        .contains("PerspectiveScale"));
}
