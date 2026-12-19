use pictura_core::PixelBuffer;
use pictura_ops::scan::detect_photos;

fn scan() -> PixelBuffer {
    let mut image = PixelBuffer::new(220, 130, 3);
    image.data.fill(240);
    let plane = image.pixel_count();
    for (cx, cy, w, h, angle) in [
        (58.0_f64, 62.0_f64, 65.0_f64, 36.0_f64, 12.0_f64),
        (161.0, 68.0, 59.0, 32.0, -9.0),
    ] {
        let (sin, cos) = angle.to_radians().sin_cos();
        for y in 0..image.height {
            for x in 0..image.width {
                let (dx, dy) = (x as f64 - cx, y as f64 - cy);
                let (u, v) = (dx * cos + dy * sin, -dx * sin + dy * cos);
                if u.abs() <= w / 2.0 && v.abs() <= h / 2.0 {
                    let i = y as usize * image.width as usize + x as usize;
                    for c in 0..3 {
                        image.data[c * plane + i] = if u.abs() < 5.0 && v.abs() < 5.0 {
                            20
                        } else if u.abs() < 10.0 && v.abs() < 10.0 {
                            240
                        } else if u.abs() > w / 2.0 - 3.0 || v.abs() > h / 2.0 - 3.0 {
                            25
                        } else {
                            (60 + ((x + 2 * y + c as u32 * 23) % 125)) as u8
                        };
                    }
                }
            }
        }
    }
    image
}

#[test]
fn detects_tilted_textured_photos() {
    let photos = detect_photos(&scan()).expect("detect");
    assert_eq!(photos.len(), 2);
    let mut photos = photos;
    photos.sort_by(|a, b| a.center_x.total_cmp(&b.center_x));
    for (photo, expected_width, expected_height, expected_angle) in
        [(photos[0], 65.0, 36.0, 12.0), (photos[1], 59.0, 32.0, -9.0)]
    {
        assert!((photo.width - expected_width).abs() <= 3.0);
        assert!((photo.height - expected_height).abs() <= 3.0);
        assert!((photo.angle - expected_angle).abs() <= 2.0);
    }
}

#[test]
fn uniform_scan_has_no_photos() {
    let mut image = PixelBuffer::new(80, 80, 3);
    image.data.fill(240);
    assert!(detect_photos(&image).expect("detect").is_empty());
}

fn scan_with_components(count: usize) -> PixelBuffer {
    let mut image = PixelBuffer::new(175, 165, 3);
    image.data.fill(240);
    let plane = image.pixel_count();
    for index in 0..count {
        let row = index / 17;
        let column = index % 17;
        for y in 0..8 {
            for x in 0..8 {
                let i = (row * 10 + y + 2) * image.width as usize + column * 10 + x + 2;
                for channel in 0..3 {
                    image.data[channel * plane + i] = 20;
                }
            }
        }
    }
    image
}

#[test]
fn rejects_excessive_candidate_count() {
    let at_limit = detect_photos(&scan_with_components(256)).expect("detect at candidate limit");
    assert_eq!(at_limit.len(), 256);
    let error = detect_photos(&scan_with_components(257)).expect_err("reject excess candidates");
    assert!(
        matches!(error, pictura_ops::OpsError::InvalidParams(message)
        if message == "too many scan photo candidates")
    );
}
