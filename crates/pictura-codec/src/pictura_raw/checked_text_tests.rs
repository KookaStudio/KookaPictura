use super::pictura_raw_from_text_checked;

#[test]
fn checked_text_accepts_recognized_reordered_values() {
    let settings = pictura_raw_from_text_checked("Tint=2;Ex12=0.5").unwrap();
    assert_eq!(settings.basic.exposure, Some(0.5));
    assert_eq!(settings.basic.tint, Some(2.0));
}

#[test]
fn checked_text_refuses_unknown_duplicate_and_malformed_values() {
    for text in ["Fake=1", "Ex12=nope", "Ex12=1;Ex12=2", "broken", "Ex12=NaN"] {
        assert!(pictura_raw_from_text_checked(text).is_err(), "{text}");
    }
}
