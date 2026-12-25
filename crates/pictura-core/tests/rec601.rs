use pictura_core::rec601_luma;

#[test]
fn rec601_rounds_byte_samples() {
    assert_eq!(rec601_luma(255, 0, 0), 76);
    assert_eq!(rec601_luma(0, 255, 0), 150);
    assert_eq!(rec601_luma(0, 0, 255), 29);
    assert_eq!(rec601_luma(0, 0, 249), 28);
    assert_eq!(rec601_luma(0, 0, 250), 29);
    assert_eq!(rec601_luma(0, 0, 251), 29);
    for grey in 0..=255 {
        assert_eq!(rec601_luma(grey, grey, grey), grey);
    }
}
